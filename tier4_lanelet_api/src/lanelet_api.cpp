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
#include <utility>

namespace tier4_lanelet_api
{

LaneletApi::LaneletApi(const rclcpp::NodeOptions & options) : Node("lanelet_api", options)
{
  using autoware::agnocast_wrapper::polling::create_polling_subscriber;
  using std::placeholders::_1;

  const auto rate = declare_parameter<double>("rate");
  xy_distance_ = declare_parameter<double>("route_start_lane_candidates.xy_distance");
  z_distance_ = declare_parameter<double>("route_start_lane_candidates.z_distance");
  yaw_angle_ = declare_parameter<double>("route_start_lane_candidates.yaw_angle");
  yaw_weight_ = declare_parameter<double>("route_start_lane_candidates.priority_yaw_weight");

  pub_route_start_lane_candidates_ = create_publisher<RouteStartLaneCandidatesMsg>(
    "/api/external/get/route_start_lane_candidates", rclcpp::QoS(1));
  sub_map_ = create_subscription<LaneletMapBin>(
    "/map/vector_map", rclcpp::QoS(1).transient_local(), std::bind(&LaneletApi::on_map, this, _1));
  sub_kinematics_ = create_polling_subscriber<VehicleKinematics>(
    this, "/api/vehicle/kinematics", rclcpp::QoS(1).best_effort());
  sub_localization_state_ = create_polling_subscriber<LocalizationState>(
    this, "/api/localization/initialization_state", rclcpp::QoS(1).transient_local());

  map_ = nullptr;

  const auto period = rclcpp::Rate(rate).period();
  timer_ =
    autoware::agnocast_wrapper::create_timer(this, get_clock(), period, [this]() { on_timer(); });
}

void LaneletApi::on_map(const LaneletMapBin & msg)
{
  map_ = autoware::experimental::lanelet2_utils::from_autoware_map_msgs(msg);
  route_start_lane_candidates_ = std::make_unique<RouteStartLaneCandidates>(map_);
}

void LaneletApi::on_timer()
{
  // Publish as unavailable until the required data is ready.
  auto msg = ALLOCATE_OUTPUT_MESSAGE_UNIQUE(pub_route_start_lane_candidates_);
  msg->stamp = now();
  msg->available = false;

  const auto kinematics = sub_kinematics_->take_data();
  const auto localization_state = sub_localization_state_->take_data();
  const auto is_localized =
    localization_state && localization_state->state == LocalizationState::INITIALIZED;

  if (route_start_lane_candidates_ && kinematics && is_localized) {
    const auto candidates = RouteStartLaneCandidates::sort_lanelets(
      route_start_lane_candidates_->find_lanelets(
        kinematics->pose.pose.pose, xy_distance_, z_distance_, yaw_angle_),
      yaw_weight_);

    msg->stamp = kinematics->pose.header.stamp;
    msg->available = true;
    for (const auto & candidate : candidates) {
      msg->ids.push_back(candidate.lanelet.id());
    }
  }
  pub_route_start_lane_candidates_->publish(std::move(msg));
}

}  // namespace tier4_lanelet_api

#include <rclcpp_components/register_node_macro.hpp>
RCLCPP_COMPONENTS_REGISTER_NODE(tier4_lanelet_api::LaneletApi)
