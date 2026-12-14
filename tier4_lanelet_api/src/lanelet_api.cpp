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

#include "lanelet_api.hpp"

#include <autoware/lanelet2_utils/conversion.hpp>

#include <memory>

namespace tier4_lanelet_api
{

LaneletApi::LaneletApi(const rclcpp::NodeOptions & options) : Node("lanelet_api", options)
{
  using std::placeholders::_1;

  sub_map_ = create_subscription<LaneletMapBin>(
    "/map/vector_map", rclcpp::QoS(1).transient_local(), std::bind(&LaneletApi::on_map, this, _1));
  sub_kinematic_state_ = autoware::agnocast_wrapper::polling::create_polling_subscriber<Odometry>(
    this, "/localization/kinematic_state", rclcpp::QoS(1));

  map_ = nullptr;
}

void LaneletApi::on_map(const LaneletMapBin & msg)
{
  map_ = autoware::experimental::lanelet2_utils::from_autoware_map_msgs(msg);
  pose_lane_candidates_ = std::make_unique<PoseLaneCandidates>(map_);
}

}  // namespace tier4_lanelet_api

#include <rclcpp_components/register_node_macro.hpp>
RCLCPP_COMPONENTS_REGISTER_NODE(tier4_lanelet_api::LaneletApi)
