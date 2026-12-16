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

// Measure the processing time of RouteStartLaneCandidates for a large grid map.
// Usage: benchmark_route_start_lane_candidates [grid_size=100] [iterations=1000]

#include "grid_map_generator.hpp"
#include "route_start_lane_candidates.hpp"

#include <lanelet2_core/geometry/Lanelet.h>
#include <tf2/LinearMath/Quaternion.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

namespace
{

using Clock = std::chrono::steady_clock;

double elapsed_ms(const Clock::time_point & start)
{
  return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

// Pose at the middle of the lanelet centerline, heading along it.
geometry_msgs::msg::Pose make_pose_on(const lanelet::ConstLanelet & lanelet)
{
  const auto centerline = lanelet.centerline2d();
  const auto i = centerline.size() / 2;
  const auto p0 = centerline[i - 1].basicPoint();
  const auto p1 = centerline[i].basicPoint();
  const auto p = (p0 + p1) / 2.0;

  tf2::Quaternion q;
  q.setRPY(0.0, 0.0, std::atan2(p1.y() - p0.y(), p1.x() - p0.x()));
  geometry_msgs::msg::Pose pose;
  pose.position.x = p.x();
  pose.position.y = p.y();
  pose.orientation.x = q.x();
  pose.orientation.y = q.y();
  pose.orientation.z = q.z();
  pose.orientation.w = q.w();
  return pose;
}

}  // namespace

int main(int argc, char ** argv)
{
  using tier4_lanelet_api::RouteStartLaneCandidates;

  tier4_lanelet_api::test::GridMapConfig config;
  config.rows = config.cols = argc > 1 ? std::atoi(argv[1]) : 100;
  const int iterations = argc > 2 ? std::atoi(argv[2]) : 1000;

  auto start = Clock::now();
  const auto map = tier4_lanelet_api::test::generate_grid_map(config);
  std::printf("grid      : %d x %d\n", config.rows, config.cols);
  std::printf("lanelets  : %zu\n", map->laneletLayer.size());
  std::printf("generate  : %.1f ms\n", elapsed_ms(start));

  start = Clock::now();
  const RouteStartLaneCandidates candidates(map);
  std::printf("construct : %.3f ms\n", elapsed_ms(start));

  // Query at the poses on random lanelets.
  std::vector<lanelet::ConstLanelet> lanelets(map->laneletLayer.begin(), map->laneletLayer.end());
  std::mt19937 rng(0);
  std::uniform_int_distribution<size_t> dist(0, lanelets.size() - 1);
  std::vector<geometry_msgs::msg::Pose> poses;
  for (int i = 0; i < iterations; ++i) {
    poses.push_back(make_pose_on(lanelets[dist(rng)]));
  }

  // The first query includes the lazy computation of the centerlines and polygons.
  start = Clock::now();
  candidates.find_lanelets(poses.front(), 0.0, 1.5, M_PI_4);
  std::printf("first     : %.3f ms\n", elapsed_ms(start));

  std::vector<double> times;
  size_t found = 0;
  for (const auto & pose : poses) {
    start = Clock::now();
    const auto result = RouteStartLaneCandidates::sort_lanelets(
      candidates.find_lanelets(pose, 0.0, 1.5, M_PI_4), 1.0);
    times.push_back(elapsed_ms(start));
    found += result.size();
  }
  std::sort(times.begin(), times.end());
  double sum = 0.0;
  for (const auto t : times) sum += t;
  std::printf(
    "query     : mean %.4f ms, median %.4f ms, max %.4f ms (%d poses)\n", sum / times.size(),
    times[times.size() / 2], times.back(), iterations);
  std::printf("candidates: %.2f per pose\n", static_cast<double>(found) / iterations);
  return 0;
}
