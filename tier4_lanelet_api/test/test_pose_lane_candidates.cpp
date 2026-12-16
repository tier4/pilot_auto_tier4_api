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

#include "pose_lane_candidates.hpp"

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

// The pose on the road shoulder 48, which is adjacent to the road 1124.
constexpr double x = 188.5;
constexpr double y = 456.0;
constexpr double z = 100.0;
constexpr double yaw = M_PI_2;
constexpr lanelet::Id shoulder_id = 48;
constexpr lanelet::Id road_id = 1124;
constexpr double deg45 = M_PI_4;

}  // namespace

TEST(PoseLaneCandidates, InsideLanelet)
{
  const PoseLaneCandidates candidates(load_map());
  const auto ids =
    to_sorted_ids(candidates.find_lanelets(make_pose(x, y, z, yaw), 0.0, 1.5, deg45));
  EXPECT_EQ(ids, std::vector<lanelet::Id>{shoulder_id});
}

TEST(PoseLaneCandidates, OppositeDirection)
{
  const PoseLaneCandidates candidates(load_map());
  const auto ids =
    to_sorted_ids(candidates.find_lanelets(make_pose(x, y, z, -yaw), 0.0, 1.5, deg45));
  EXPECT_TRUE(ids.empty());
}

TEST(PoseLaneCandidates, HeightDifference)
{
  const PoseLaneCandidates candidates(load_map());
  const auto above =
    to_sorted_ids(candidates.find_lanelets(make_pose(x, y, z + 2.0, yaw), 0.0, 1.5, deg45));
  const auto below =
    to_sorted_ids(candidates.find_lanelets(make_pose(x, y, z - 2.0, yaw), 0.0, 1.5, deg45));
  const auto close =
    to_sorted_ids(candidates.find_lanelets(make_pose(x, y, z + 1.0, yaw), 0.0, 1.5, deg45));
  EXPECT_TRUE(above.empty());
  EXPECT_TRUE(below.empty());
  EXPECT_EQ(close, std::vector<lanelet::Id>{shoulder_id});
}

TEST(PoseLaneCandidates, NearbyLanelet)
{
  const PoseLaneCandidates candidates(load_map());
  const auto ids =
    to_sorted_ids(candidates.find_lanelets(make_pose(x, y, z, yaw), 5.0, 1.5, deg45));
  EXPECT_NE(std::find(ids.begin(), ids.end(), shoulder_id), ids.end());
  EXPECT_NE(std::find(ids.begin(), ids.end(), road_id), ids.end());
}

TEST(PoseLaneCandidates, DistanceAndAngle)
{
  const PoseLaneCandidates candidates(load_map());
  const auto result = candidates.find_lanelets(make_pose(x, y, z, yaw + 0.1), 5.0, 1.5, deg45);
  const auto shoulder = std::find_if(
    result.begin(), result.end(), [](const auto & c) { return c.lanelet.id() == shoulder_id; });
  const auto road = std::find_if(
    result.begin(), result.end(), [](const auto & c) { return c.lanelet.id() == road_id; });
  ASSERT_NE(shoulder, result.end());
  ASSERT_NE(road, result.end());
  EXPECT_LT(shoulder->distance, road->distance);
  EXPECT_NEAR(shoulder->angle, 0.1, 0.05);
  EXPECT_GE(road->angle, 0.0);
}

TEST(PoseLaneCandidates, SortByScore)
{
  const LaneletCandidates input = {
    make_candidate(1, 1.0, 0.0),  // score 1.0
    make_candidate(2, 0.2, 0.5),  // score 0.7
    make_candidate(3, 0.5, 0.0),  // score 0.5
  };
  EXPECT_EQ(
    to_ids(PoseLaneCandidates::sort_lanelets(input, 1.0)), (std::vector<lanelet::Id>{3, 2, 1}));
  EXPECT_EQ(
    to_ids(PoseLaneCandidates::sort_lanelets(input, 0.0)), (std::vector<lanelet::Id>{2, 3, 1}));
  EXPECT_EQ(
    to_ids(PoseLaneCandidates::sort_lanelets(input, 2.0)), (std::vector<lanelet::Id>{3, 1, 2}));
}

TEST(PoseLaneCandidates, SortKeepsOrderOfEqualScore)
{
  const LaneletCandidates input = {
    make_candidate(1, 0.5, 0.0),
    make_candidate(2, 0.0, 0.5),
  };
  EXPECT_EQ(
    to_ids(PoseLaneCandidates::sort_lanelets(input, 1.0)), (std::vector<lanelet::Id>{1, 2}));
}

TEST(PoseLaneCandidates, SortNearbyLanelet)
{
  const PoseLaneCandidates candidates(load_map());
  const auto result = PoseLaneCandidates::sort_lanelets(
    candidates.find_lanelets(make_pose(x, y, z, yaw), 5.0, 1.5, deg45), 1.0);
  const auto ids = to_ids(result);
  ASSERT_FALSE(ids.empty());
  EXPECT_EQ(ids.front(), shoulder_id);
}

}  // namespace tier4_lanelet_api
