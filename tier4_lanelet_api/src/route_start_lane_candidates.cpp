// Copyright 2026 TIER IV, Inc.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "route_start_lane_candidates.hpp"

#include <autoware_utils_math/normalization.hpp>

#include <tf2_geometry_msgs/tf2_geometry_msgs.hpp>

#include <boost/geometry/algorithms/distance.hpp>

#include <lanelet2_core/geometry/BoundingBox.h>
#include <lanelet2_core/geometry/Lanelet.h>
#include <tf2/utils.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <unordered_set>

namespace tier4_lanelet_api
{

namespace
{

constexpr char road_subtype[] = "road";
constexpr char shoulder_subtype[] = "road_shoulder";

struct ClosestPoint
{
  lanelet::BasicPoint3d point;  // Closest point on the line string (2D projection, z interpolated).
  double yaw;                   // Direction of the segment containing the closest point.
  double distance;              // 2D distance from the query point.
};

std::optional<ClosestPoint> find_closest_point(
  const lanelet::ConstLineString3d & line, const lanelet::BasicPoint2d & query)
{
  std::optional<ClosestPoint> result;
  for (size_t i = 1; i < line.size(); ++i) {
    const lanelet::BasicPoint3d p0 = line[i - 1].basicPoint();
    const lanelet::BasicPoint3d p1 = line[i].basicPoint();
    const lanelet::BasicPoint2d d = p1.head<2>() - p0.head<2>();
    const double length2 = d.squaredNorm();
    if (length2 <= 0.0) continue;

    const double t = std::clamp((query - p0.head<2>()).dot(d) / length2, 0.0, 1.0);
    const lanelet::BasicPoint3d point = p0 + t * (p1 - p0);
    const double distance = (query - point.head<2>()).norm();
    if (!result || distance < result->distance) {
      result = ClosestPoint{point, std::atan2(d.y(), d.x()), distance};
    }
  }
  return result;
}

std::optional<double> calc_lanelet_height(
  const lanelet::ConstLanelet & lanelet, const lanelet::BasicPoint2d & query)
{
  // Interpolate the heights of the left and right bounds by the distances to them.
  const auto l = find_closest_point(lanelet.leftBound(), query);
  const auto r = find_closest_point(lanelet.rightBound(), query);
  if (!l || !r) return std::nullopt;

  const double sum = l->distance + r->distance;
  if (sum <= 0.0) return l->point.z();
  return (l->point.z() * r->distance + r->point.z() * l->distance) / sum;
}

bool is_subtype(const lanelet::ConstLanelet & lanelet, const std::string & subtype)
{
  return lanelet.attributeOr(lanelet::AttributeName::Subtype, "") == subtype;
}

std::optional<LaneletCandidate> make_candidate(
  const lanelet::ConstLanelet & lanelet, const lanelet::BasicPoint2d & point, double pose_yaw)
{
  // Use the closest segment of the centerline.
  const auto centerline = find_closest_point(lanelet.centerline(), point);
  if (!centerline) return std::nullopt;
  const auto angle = std::abs(autoware_utils_math::normalize_radian(centerline->yaw - pose_yaw));
  return LaneletCandidate{lanelet, centerline->distance, angle};
}

}  // namespace

RouteStartLaneCandidates::RouteStartLaneCandidates(const lanelet::LaneletMapConstPtr & map)
: map_(map)
{
}

LaneletCandidates RouteStartLaneCandidates::find_lanelets(
  const geometry_msgs::msg::Pose & pose, double xy_distance, double z_distance,
  double yaw_angle) const
{
  const lanelet::BasicPoint2d point(pose.position.x, pose.position.y);
  const lanelet::BasicPoint2d offset(xy_distance, xy_distance);
  const lanelet::BoundingBox2d bbox(point - offset, point + offset);
  const double pose_yaw = tf2::getYaw(pose.orientation);

  LaneletCandidates result;
  std::unordered_set<lanelet::Id> ids;
  const auto add = [&](const lanelet::ConstLanelet & lanelet) {
    // The values depend only on the lanelet, so the duplicates can be simply ignored.
    if (ids.count(lanelet.id())) return;
    if (const auto candidate = make_candidate(lanelet, point, pose_yaw)) {
      ids.insert(lanelet.id());
      result.push_back(*candidate);
    }
  };

  for (const auto & lanelet : map_->laneletLayer.search(bbox)) {
    const bool is_road = is_subtype(lanelet, road_subtype);
    const bool is_shoulder = is_subtype(lanelet, shoulder_subtype);
    if (!is_road && !is_shoulder) continue;

    // Check the distance in the XY plane. The distance is zero if the point is inside.
    const auto polygon = lanelet.polygon2d().basicPolygon();
    if (xy_distance < boost::geometry::distance(point, polygon)) continue;

    // Check the distance in the Z direction.
    const auto lanelet_height = calc_lanelet_height(lanelet, point);
    if (!lanelet_height) continue;
    if (z_distance < std::abs(*lanelet_height - pose.position.z)) continue;

    // Check the angle in the XY plane.
    const auto candidate = make_candidate(lanelet, point, pose_yaw);
    if (!candidate) continue;
    if (yaw_angle < candidate->angle) continue;

    if (is_road) {
      add(lanelet);
    } else {
      // The shoulder cannot be included in the route, so use the adjacent roads instead.
      for (const auto & road : find_adjacent_roads(lanelet)) {
        add(road);
      }
    }
  }
  return result;
}

lanelet::ConstLanelets RouteStartLaneCandidates::find_adjacent_roads(
  const lanelet::ConstLanelet & shoulder) const
{
  // Find the roads whose bound is the same line string as the shoulder bound.
  lanelet::ConstLanelets result;
  for (const auto & lanelet : map_->laneletLayer.findUsages(shoulder.leftBound())) {
    if (is_subtype(lanelet, road_subtype) && lanelet.rightBound() == shoulder.leftBound()) {
      result.push_back(lanelet);
    }
  }
  for (const auto & lanelet : map_->laneletLayer.findUsages(shoulder.rightBound())) {
    if (is_subtype(lanelet, road_subtype) && lanelet.leftBound() == shoulder.rightBound()) {
      result.push_back(lanelet);
    }
  }
  return result;
}

LaneletCandidates RouteStartLaneCandidates::sort_lanelets(
  LaneletCandidates candidates, double yaw_weight)
{
  const auto score = [yaw_weight](const LaneletCandidate & c) {
    return c.distance + yaw_weight * c.angle;
  };
  std::stable_sort(candidates.begin(), candidates.end(), [&score](const auto & a, const auto & b) {
    return score(a) < score(b);
  });
  return candidates;
}

}  // namespace tier4_lanelet_api
