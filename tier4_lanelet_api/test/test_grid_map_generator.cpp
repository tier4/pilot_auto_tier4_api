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

#include "grid_map_generator.hpp"
#include "route_start_lane_candidates.hpp"

#include <gtest/gtest.h>
#include <tf2/LinearMath/Quaternion.h>

#include <cmath>
#include <string>

namespace tier4_lanelet_api::test
{

namespace
{

geometry_msgs::msg::Pose make_pose(double x, double y, double yaw)
{
  tf2::Quaternion q;
  q.setRPY(0.0, 0.0, yaw);
  geometry_msgs::msg::Pose pose;
  pose.position.x = x;
  pose.position.y = y;
  pose.orientation.x = q.x();
  pose.orientation.y = q.y();
  pose.orientation.z = q.z();
  pose.orientation.w = q.w();
  return pose;
}

std::string subtype(const lanelet::ConstLanelet & lanelet)
{
  return lanelet.attributeOr(lanelet::AttributeName::Subtype, "");
}

}  // namespace

TEST(GridMapGenerator, LaneletCount)
{
  GridMapConfig config;
  config.rows = 3;
  config.cols = 4;
  const int roads = 3 * (4 - 1) + 4 * (3 - 1);
  EXPECT_EQ(generate_grid_map(config)->laneletLayer.size(), 4u * roads);

  config.shoulder_width = 0.0;
  EXPECT_EQ(generate_grid_map(config)->laneletLayer.size(), 2u * roads);
}

TEST(GridMapGenerator, LaneDirectionAndShoulder)
{
  // The road from (0, 0) to (100, 0): the lane to +X is on y < 0 and the lane to -X is on y > 0.
  const GridMapConfig config;
  const RouteStartLaneCandidates candidates(generate_grid_map(config));
  const double x = config.block_size / 2.0;
  const double w = config.lane_width;
  const double s = config.shoulder_width;

  const auto forward = candidates.find_lanelets(make_pose(x, -w / 2, 0.0), 0.0, 1.5, M_PI_4);
  const auto backward = candidates.find_lanelets(make_pose(x, +w / 2, M_PI), 0.0, 1.5, M_PI_4);
  const auto shoulder = candidates.find_lanelets(make_pose(x, -w - s / 2, 0.0), 0.0, 1.5, M_PI_4);
  const auto opposite = candidates.find_lanelets(make_pose(x, -w / 2, M_PI), 0.0, 1.5, M_PI_4);

  ASSERT_EQ(forward.size(), 1u);
  ASSERT_EQ(backward.size(), 1u);
  ASSERT_EQ(shoulder.size(), 1u);
  EXPECT_EQ(subtype(forward[0].lanelet), "road");
  EXPECT_EQ(subtype(backward[0].lanelet), "road");
  EXPECT_NE(forward[0].lanelet.id(), backward[0].lanelet.id());
  EXPECT_EQ(shoulder[0].lanelet.id(), forward[0].lanelet.id());
  EXPECT_NEAR(forward[0].distance, 0.0, 1e-6);  // The pose is on the lane centerline.
  EXPECT_TRUE(opposite.empty());
}

TEST(GridMapGenerator, VerticalRoad)
{
  // The road from (0, 0) to (0, 100): the lane to +Y is on x > 0.
  const GridMapConfig config;
  const RouteStartLaneCandidates candidates(generate_grid_map(config));
  const double y = config.block_size / 2.0;
  const double w = config.lane_width;

  const auto forward = candidates.find_lanelets(make_pose(+w / 2, y, M_PI_2), 0.0, 1.5, M_PI_4);
  const auto backward = candidates.find_lanelets(make_pose(-w / 2, y, -M_PI_2), 0.0, 1.5, M_PI_4);
  EXPECT_EQ(forward.size(), 1u);
  EXPECT_EQ(backward.size(), 1u);
}

TEST(GridMapGenerator, Intersection)
{
  // No lanelets at the intersections.
  const RouteStartLaneCandidates candidates(generate_grid_map(GridMapConfig{}));
  EXPECT_TRUE(candidates.find_lanelets(make_pose(0.0, 0.0, 0.0), 0.0, 1.5, M_PI_4).empty());
}

}  // namespace tier4_lanelet_api::test
