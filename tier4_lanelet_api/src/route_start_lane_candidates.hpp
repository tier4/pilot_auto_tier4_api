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

#ifndef ROUTE_START_LANE_CANDIDATES_HPP_
#define ROUTE_START_LANE_CANDIDATES_HPP_

#include <geometry_msgs/msg/pose.hpp>

#include <lanelet2_core/LaneletMap.h>

#include <vector>

namespace tier4_lanelet_api
{

struct LaneletCandidate
{
  lanelet::ConstLanelet lanelet;
  double distance;  // 2D distance [m] from the pose to the lanelet centerline.
  double angle;     // Absolute yaw difference [rad] between the pose and the lanelet centerline.
};

using LaneletCandidates = std::vector<LaneletCandidate>;

class RouteStartLaneCandidates
{
public:
  explicit RouteStartLaneCandidates(const lanelet::LaneletMapConstPtr & map);

  /**
   * @brief Find road lanelets that match the pose within the given thresholds.
   * @details If a road shoulder matches, the roads that share the bound with it are returned
   * instead. The distance and angle are calculated from the returned lanelet. Each lanelet appears
   * only once.
   * @param pose Reference pose.
   * @param xy_distance Max 2D distance [m] from the pose to the lanelet polygon (0 means inside).
   * @param z_distance Max height difference [m] between the pose and the lanelet at the pose.
   * @param yaw_angle Max yaw difference [rad] between the pose and the lanelet centerline.
   * @return Lanelets that satisfy all conditions with the distance and angle (unordered).
   */
  LaneletCandidates find_lanelets(
    const geometry_msgs::msg::Pose & pose, double xy_distance, double z_distance,
    double yaw_angle) const;

  /**
   * @brief Sort the candidates in ascending order of "distance + yaw_weight * angle".
   * @param candidates Candidates to sort.
   * @param yaw_weight Weight [m/rad] of the angle.
   * @return Sorted candidates. Candidates with the same score keep their original order.
   */
  static LaneletCandidates sort_lanelets(LaneletCandidates candidates, double yaw_weight);

private:
  lanelet::ConstLanelets find_adjacent_roads(const lanelet::ConstLanelet & shoulder) const;

  lanelet::LaneletMapConstPtr map_;
};

}  // namespace tier4_lanelet_api

#endif  // ROUTE_START_LANE_CANDIDATES_HPP_
