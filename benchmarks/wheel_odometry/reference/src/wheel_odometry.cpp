#include "wheel_odometry.hpp"

#include <cmath>

bool WheelOdometry::update(
  double left_position_rad,
  double right_position_rad,
  double left_velocity_rad_s,
  double right_velocity_rad_s,
  bool velocity_is_valid,
  double wheel_radius,
  double track_width,
  double sample_time)
{
  if (
    wheel_radius <= 0.0 || track_width <= 0.0 ||
    !std::isfinite(left_position_rad) || !std::isfinite(right_position_rad) ||
    !std::isfinite(sample_time))
  {
    return false;
  }

  if (!initialized_) {
    last_left_position_rad_ = left_position_rad;
    last_right_position_rad_ = right_position_rad;
    last_sample_time_ = sample_time;
    initialized_ = true;

    if (velocity_is_valid) {
      linear_velocity_ =
        wheel_radius * (left_velocity_rad_s + right_velocity_rad_s) / 2.0;
      angular_velocity_ =
        wheel_radius * (right_velocity_rad_s - left_velocity_rad_s) / track_width;
    }
    return true;
  }

  const double dt = sample_time - last_sample_time_;
  if (dt <= 0.0) {
    return false;
  }

  const double left_distance =
    (left_position_rad - last_left_position_rad_) * wheel_radius;
  const double right_distance =
    (right_position_rad - last_right_position_rad_) * wheel_radius;
  const double center_distance = (left_distance + right_distance) / 2.0;
  const double delta_yaw = (right_distance - left_distance) / track_width;

  x_ += center_distance * std::cos(yaw_ + delta_yaw / 2.0);
  y_ += center_distance * std::sin(yaw_ + delta_yaw / 2.0);
  yaw_ = std::atan2(std::sin(yaw_ + delta_yaw), std::cos(yaw_ + delta_yaw));

  if (velocity_is_valid) {
    linear_velocity_ =
      wheel_radius * (left_velocity_rad_s + right_velocity_rad_s) / 2.0;
    angular_velocity_ =
      wheel_radius * (right_velocity_rad_s - left_velocity_rad_s) / track_width;
  } else {
    linear_velocity_ = center_distance / dt;
    angular_velocity_ = delta_yaw / dt;
  }

  last_left_position_rad_ = left_position_rad;
  last_right_position_rad_ = right_position_rad;
  last_sample_time_ = sample_time;
  return true;
}

void WheelOdometry::reset_pose()
{
  x_ = 0.0;
  y_ = 0.0;
  yaw_ = 0.0;
  linear_velocity_ = 0.0;
  angular_velocity_ = 0.0;
}
