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

#ifndef GRID_MAP_GENERATOR_HPP_
#define GRID_MAP_GENERATOR_HPP_

#include <lanelet2_core/LaneletMap.h>

namespace tier4_lanelet_api::test
{

struct GridMapConfig
{
  int rows = 10;                // Number of intersections in the Y direction.
  int cols = 10;                // Number of intersections in the X direction.
  double block_size = 100.0;    // Distance [m] between adjacent intersections.
  double lane_width = 3.5;      // Width [m] of each lane.
  double shoulder_width = 1.5;  // Width [m] of each road shoulder. No shoulders if zero.
  double point_interval = 5.0;  // Interval [m] of the points of the bounds.
  double height = 0.0;          // Z coordinate [m] of all points.
};

/**
 * @brief Generate a map whose roads form a grid.
 * @details Each road between adjacent intersections has two lanes in opposite directions that
 * share the center line. If shoulder_width is positive, a road shoulder is added on the right side
 * of each lane and shares the bound with the lane. Intersections have no lanelets.
 * The number of lanelets is (2 or 4) * (rows * (cols - 1) + cols * (rows - 1)).
 */
lanelet::LaneletMapPtr generate_grid_map(const GridMapConfig & config);

}  // namespace tier4_lanelet_api::test

#endif  // GRID_MAP_GENERATOR_HPP_
