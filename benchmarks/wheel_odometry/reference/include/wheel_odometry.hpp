#pragma once

class WheelOdometry
{
public:
  bool update(
    double left_position_rad,
    double right_position_rad,
    double left_velocity_rad_s,
    double right_velocity_rad_s,
    bool velocity_is_valid,
    double wheel_radius,
    double track_width,
    double sample_time);

  void reset_pose();

  double x() const { return x_; }
  double y() const { return y_; }
  double yaw() const { return yaw_; }
  double linear_velocity() const { return linear_velocity_; }
  double angular_velocity() const { return angular_velocity_; }

private:
  bool initialized_ = false;
  double last_left_position_rad_ = 0.0;
  double last_right_position_rad_ = 0.0;
  double last_sample_time_ = 0.0;

  double x_ = 0.0;
  double y_ = 0.0;
  double yaw_ = 0.0;
  double linear_velocity_ = 0.0;
  double angular_velocity_ = 0.0;
};
