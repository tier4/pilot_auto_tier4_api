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

#include <lanelet2_core/primitives/Lanelet.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace tier4_lanelet_api::test
{

namespace
{

class Generator
{
public:
  explicit Generator(const GridMapConfig & config)
  : config_(config), map_(std::make_shared<lanelet::LaneletMap>())
  {
  }

  lanelet::LaneletMapPtr generate()
  {
    // Keep the roads away from the intersections so that crossing roads do not overlap.
    const double margin = config_.lane_width + config_.shoulder_width;
    for (int r = 0; r < config_.rows; ++r) {
      for (int c = 0; c < config_.cols; ++c) {
        const lanelet::BasicPoint2d p(c * config_.block_size, r * config_.block_size);
        if (c + 1 < config_.cols) {
          add_road(
            p + lanelet::BasicPoint2d(margin, 0.0),
            p + lanelet::BasicPoint2d(config_.block_size - margin, 0.0));
        }
        if (r + 1 < config_.rows) {
          add_road(
            p + lanelet::BasicPoint2d(0.0, margin),
            p + lanelet::BasicPoint2d(0.0, config_.block_size - margin));
        }
      }
    }
    return map_;
  }

private:
  lanelet::Id next_id() { return ++id_; }

  // Line string from a to b, shifted to the left by offset.
  lanelet::LineString3d make_line(
    const lanelet::BasicPoint2d & a, const lanelet::BasicPoint2d & b, double offset)
  {
    const lanelet::BasicPoint2d d = (b - a).normalized();
    const lanelet::BasicPoint2d n(-d.y(), d.x());
    const double length = (b - a).norm();
    const int count = std::max(1, static_cast<int>(std::ceil(length / config_.point_interval)));

    lanelet::LineString3d line(next_id());
    for (int i = 0; i <= count; ++i) {
      const lanelet::BasicPoint2d p = a + (b - a) * (static_cast<double>(i) / count) + n * offset;
      line.push_back(lanelet::Point3d(next_id(), p.x(), p.y(), config_.height));
    }
    return line;
  }

  void add_lanelet(
    const lanelet::LineString3d & left, const lanelet::LineString3d & right, const char * subtype)
  {
    lanelet::Lanelet lanelet(next_id(), left, right);
    lanelet.setAttribute(lanelet::AttributeName::Type, lanelet::AttributeValueString::Lanelet);
    lanelet.setAttribute(lanelet::AttributeName::Subtype, subtype);
    map_->add(lanelet);
  }

  void add_road(const lanelet::BasicPoint2d & a, const lanelet::BasicPoint2d & b)
  {
    const double w = config_.lane_width;
    const double s = config_.shoulder_width;
    const auto center = make_line(a, b, 0.0);
    const auto right = make_line(a, b, -w);  // Right bound of the lane from a to b.
    const auto left = make_line(a, b, +w);   // Right bound of the lane from b to a (inverted).

    add_lanelet(center, right, "road");
    add_lanelet(center.invert(), left.invert(), "road");
    if (0.0 < s) {
      add_lanelet(right, make_line(a, b, -w - s), "road_shoulder");
      add_lanelet(left.invert(), make_line(a, b, +w + s).invert(), "road_shoulder");
    }
  }

  GridMapConfig config_;
  lanelet::LaneletMapPtr map_;
  lanelet::Id id_ = 0;
};

}  // namespace

lanelet::LaneletMapPtr generate_grid_map(const GridMapConfig & config)
{
  return Generator(config).generate();
}

}  // namespace tier4_lanelet_api::test
