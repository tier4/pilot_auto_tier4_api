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

#ifndef LANELET_API_HPP_
#define LANELET_API_HPP_

#include <autoware/agnocast_wrapper/node.hpp>
#include <rclcpp/rclcpp.hpp>

#include <autoware_map_msgs/msg/lanelet_map_bin.hpp>

#include <lanelet2_core/LaneletMap.h>

namespace tier4_lanelet_api
{

class LaneletApi : public autoware::agnocast_wrapper::Node
{
public:
  explicit LaneletApi(const rclcpp::NodeOptions & options);

private:
  using LaneletMapBin = autoware_map_msgs::msg::LaneletMapBin;

  void on_map(const LaneletMapBin & msg);

  AUTOWARE_SUBSCRIPTION_PTR(LaneletMapBin) sub_map_;
  lanelet::LaneletMapConstPtr map_;
};

}  // namespace tier4_lanelet_api

#endif  // LANELET_API_HPP_
