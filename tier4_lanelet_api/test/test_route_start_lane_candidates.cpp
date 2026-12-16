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

#include <ament_index_cpp/get_package_share_directory.hpp>
#include <autoware/lanelet2_utils/conversion.hpp>
#include <autoware_test_utils/autoware_test_utils.hpp>

#include <gtest/gtest.h>
#include <tf2/LinearMath/Quaternion.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace tier4_lanelet_api
{

namespace
{

lanelet::LaneletMapConstPtr load_map()
{
  const auto dir = ament_index_cpp::get_package_share_directory("autoware_test_utils");
  const auto msg =
    autoware::test_utils::make_map_bin_msg(dir + "/test_map/road_shoulder/lanelet2_map.osm");
  return autoware::experimental::lanelet2_utils::from_autoware_map_msgs(msg);
}

geometry_msgs::msg::Pose make_pose(double x, double y, double z, double yaw)
{
  tf2::Quaternion q;
  q.setRPY(0.0, 0.0, yaw);
  geometry_msgs::msg::Pose pose;
  pose.position.x = x;
  pose.position.y = y;
  pose.position.z = z;
  pose.orientation.x = q.x();
  pose.orientation.y = q.y();
  pose.orientation.z = q.z();
  pose.orientation.w = q.w();
  return pose;
}

std::vector<lanelet::Id> to_ids(const LaneletCandidates & candidates)
{
  std::vector<lanelet::Id> ids;
  for (const auto & candidate : candidates) ids.push_back(candidate.lanelet.id());
  return ids;
}

std::vector<lanelet::Id> to_sorted_ids(const LaneletCandidates & candidates)
{
  auto ids = to_ids(candidates);
  std::sort(ids.begin(), ids.end());
  return ids;
}

LaneletCandidate make_candidate(lanelet::Id id, double distance, double angle)
{
  return LaneletCandidate{lanelet::Lanelet(id), distance, angle};
}

// The pose on the road shoulder 48, which shares the bound with the road 1124.
constexpr double x = 188.5;
constexpr double y = 456.0;
constexpr double z = 100.0;
constexpr double yaw = M_PI_2;
constexpr double road_x = 192.0;  // The pose on the road 1124.
constexpr lanelet::Id shoulder_id = 48;
constexpr lanelet::Id road_id = 1124;
constexpr double deg45 = M_PI_4;

}  // namespace

TEST(RouteStartLaneCandidates, InsideRoad)
{
  const RouteStartLaneCandidates candidates(load_map());
  const auto ids =
    to_sorted_ids(candidates.find_lanelets(make_pose(road_x, y, z, yaw), 0.0, 1.5, deg45));
  EXPECT_EQ(ids, std::vector<lanelet::Id>{road_id});
}

TEST(RouteStartLaneCandidates, InsideShoulder)
{
  // The shoulder itself is not a candidate, but the adjacent road is.
  const RouteStartLaneCandidates candidates(load_map());
  const auto ids =
    to_sorted_ids(candidates.find_lanelets(make_pose(x, y, z, yaw), 0.0, 1.5, deg45));
  EXPECT_EQ(ids, std::vector<lanelet::Id>{road_id});
}

TEST(RouteStartLaneCandidates, OppositeDirection)
{
  const RouteStartLaneCandidates candidates(load_map());
  const auto ids =
    to_sorted_ids(candidates.find_lanelets(make_pose(x, y, z, -yaw), 0.0, 1.5, deg45));
  EXPECT_TRUE(ids.empty());
}

TEST(RouteStartLaneCandidates, HeightDifference)
{
  const RouteStartLaneCandidates candidates(load_map());
  const auto above =
    to_sorted_ids(candidates.find_lanelets(make_pose(x, y, z + 2.0, yaw), 0.0, 1.5, deg45));
  const auto below =
    to_sorted_ids(candidates.find_lanelets(make_pose(x, y, z - 2.0, yaw), 0.0, 1.5, deg45));
  const auto close =
    to_sorted_ids(candidates.find_lanelets(make_pose(x, y, z + 1.0, yaw), 0.0, 1.5, deg45));
  EXPECT_TRUE(above.empty());
  EXPECT_TRUE(below.empty());
  EXPECT_EQ(close, std::vector<lanelet::Id>{road_id});
}

TEST(RouteStartLaneCandidates, NoDuplicates)
{
  // The road 1124 matches both directly and via the shoulder 48, but appears only once.
  const RouteStartLaneCandidates candidates(load_map());
  const auto ids =
    to_sorted_ids(candidates.find_lanelets(make_pose(x, y, z, yaw), 5.0, 1.5, deg45));
  EXPECT_EQ(std::count(ids.begin(), ids.end(), road_id), 1);
  EXPECT_EQ(std::count(ids.begin(), ids.end(), shoulder_id), 0);
  EXPECT_EQ(std::adjacent_find(ids.begin(), ids.end()), ids.end());
}

TEST(RouteStartLaneCandidates, DistanceAndAngle)
{
  const RouteStartLaneCandidates candidates(load_map());
  const auto road = candidates.find_lanelets(make_pose(road_x, y, z, yaw + 0.1), 0.0, 1.5, deg45);
  ASSERT_EQ(road.size(), 1u);
  EXPECT_LT(road[0].distance, 1.0);
  EXPECT_NEAR(road[0].angle, 0.1, 0.05);

  // The values of the candidate via the shoulder are calculated from the adjacent road.
  const auto shoulder = candidates.find_lanelets(make_pose(x, y, z, yaw + 0.1), 0.0, 1.5, deg45);
  ASSERT_EQ(shoulder.size(), 1u);
  EXPECT_EQ(shoulder[0].lanelet.id(), road_id);
  EXPECT_NEAR(shoulder[0].distance, road[0].distance + (road_x - x), 0.5);
  EXPECT_NEAR(shoulder[0].angle, road[0].angle, 0.05);
}

TEST(RouteStartLaneCandidates, SortByScore)
{
  const LaneletCandidates input = {
    make_candidate(1, 1.0, 0.0),  // score 1.0
    make_candidate(2, 0.2, 0.5),  // score 0.7
    make_candidate(3, 0.5, 0.0),  // score 0.5
  };
  const auto sort = [&input](double weight) {
    return to_ids(RouteStartLaneCandidates::sort_lanelets(input, weight));
  };
  EXPECT_EQ(sort(1.0), (std::vector<lanelet::Id>{3, 2, 1}));
  EXPECT_EQ(sort(0.0), (std::vector<lanelet::Id>{2, 3, 1}));
  EXPECT_EQ(sort(2.0), (std::vector<lanelet::Id>{3, 1, 2}));
}

TEST(RouteStartLaneCandidates, SortKeepsOrderOfEqualScore)
{
  const LaneletCandidates input = {
    make_candidate(1, 0.5, 0.0),
    make_candidate(2, 0.0, 0.5),
  };
  const auto ids = to_ids(RouteStartLaneCandidates::sort_lanelets(input, 1.0));
  EXPECT_EQ(ids, (std::vector<lanelet::Id>{1, 2}));
}

}  // namespace tier4_lanelet_api
