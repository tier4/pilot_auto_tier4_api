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

#include "route_start_lane_candidates.hpp"

#include <autoware/agnocast_wrapper/node.hpp>
#include <autoware/agnocast_wrapper/polling_subscriber.hpp>
#include <rclcpp/rclcpp.hpp>

#include <autoware_adapi_v1_msgs/msg/localization_initialization_state.hpp>
#include <autoware_adapi_v1_msgs/msg/vehicle_kinematics.hpp>
#include <autoware_map_msgs/msg/lanelet_map_bin.hpp>
#include <tier4_external_api_msgs/msg/route_start_lane_candidates.hpp>

#include <lanelet2_core/LaneletMap.h>

#include <memory>

namespace tier4_lanelet_api
{

class LaneletApi : public autoware::agnocast_wrapper::Node
{
public:
  explicit LaneletApi(const rclcpp::NodeOptions & options);

private:
  using LaneletMapBin = autoware_map_msgs::msg::LaneletMapBin;
  using VehicleKinematics = autoware_adapi_v1_msgs::msg::VehicleKinematics;
  using LocalizationState = autoware_adapi_v1_msgs::msg::LocalizationInitializationState;
  using RouteStartLaneCandidatesMsg = tier4_external_api_msgs::msg::RouteStartLaneCandidates;

  void on_map(const LaneletMapBin & msg);
  void on_timer();

  template <typename T>
  using PollingSubscriber = autoware::agnocast_wrapper::polling::PollingSubscriber<T>;

  AUTOWARE_TIMER_PTR timer_;
  AUTOWARE_PUBLISHER_PTR(RouteStartLaneCandidatesMsg) pub_route_start_lane_candidates_;
  AUTOWARE_SUBSCRIPTION_PTR(LaneletMapBin) sub_map_;
  PollingSubscriber<VehicleKinematics>::SharedPtr sub_kinematics_;
  PollingSubscriber<LocalizationState>::SharedPtr sub_localization_state_;

  lanelet::LaneletMapConstPtr map_;
  std::unique_ptr<RouteStartLaneCandidates> route_start_lane_candidates_;

  double xy_distance_;
  double z_distance_;
  double yaw_angle_;
  double yaw_weight_;
};

}  // namespace tier4_lanelet_api

#endif  // LANELET_API_HPP_
