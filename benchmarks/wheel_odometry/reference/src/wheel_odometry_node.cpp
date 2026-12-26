#include "wheel_odometry.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <memory>
#include <string>

#include "geometry_msgs/msg/transform_stamped.hpp"
#include "nav_msgs/msg/odometry.hpp"
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/joint_state.hpp"
#include "std_srvs/srv/trigger.hpp"
#include "tf2/LinearMath/Quaternion.h"
#include "tf2_ros/transform_broadcaster.h"

using namespace std::chrono_literals;
using std::placeholders::_1;
using std::placeholders::_2;

class WheelOdometryNode final : public rclcpp::Node
{
public:
  WheelOdometryNode()
  : Node("wheel_odometry")
  {
    const std::string node_namespace = this->get_namespace();
    const std::string frame_prefix =
      node_namespace.size() > 1 ? node_namespace.substr(1) + "/" : "";

    wheel_radius_ = this->declare_parameter<double>("wheel_radius", 0.0625);
    track_width_ = this->declare_parameter<double>("track_width", 0.720);
    publish_tf_ = this->declare_parameter<bool>("publish_tf", false);
    frame_id_ =
      this->declare_parameter<std::string>("frame_id", frame_prefix + "odom");
    child_frame_id_ = this->declare_parameter<std::string>(
      "child_frame_id", frame_prefix + "base_footprint");
    left_joint_name_ = this->declare_parameter<std::string>(
      "left_joint_name", "left_wheel_joint");
    right_joint_name_ = this->declare_parameter<std::string>(
      "right_joint_name", "right_wheel_joint");
    joint_states_topic_ = this->declare_parameter<std::string>(
      "joint_states_topic", "joint_states");
    data_timeout_seconds_ =
      this->declare_parameter<double>("data_timeout", 10.0);

    if (wheel_radius_ <= 0.0) {
      throw std::invalid_argument("wheel_radius must be greater than zero");
    }
    if (track_width_ <= 0.0) {
      throw std::invalid_argument("track_width must be greater than zero");
    }

    odometry_publisher_ =
      this->create_publisher<nav_msgs::msg::Odometry>("wheel/odom", 5);
    joint_state_subscription_ =
      this->create_subscription<sensor_msgs::msg::JointState>(
      joint_states_topic_,
      rclcpp::QoS(10),
      std::bind(&WheelOdometryNode::joint_state_callback, this, _1));
    reset_service_ = this->create_service<std_srvs::srv::Trigger>(
      "reset_odometry",
      std::bind(&WheelOdometryNode::reset_odometry, this, _1, _2));
    tf_broadcaster_ =
      std::make_unique<tf2_ros::TransformBroadcaster>(*this);
    watchdog_timer_ = this->create_wall_timer(
      1s, std::bind(&WheelOdometryNode::check_data_timeout, this));

    last_joint_state_time_ = this->now();

    RCLCPP_INFO(
      this->get_logger(),
      "Reading %s from joints [%s, %s]",
      joint_states_topic_.c_str(),
      left_joint_name_.c_str(),
      right_joint_name_.c_str());
    RCLCPP_INFO(
      this->get_logger(),
      "wheel_radius=%.4f m, track_width=%.4f m",
      wheel_radius_,
      track_width_);
  }

private:
  std::size_t find_joint(
    const sensor_msgs::msg::JointState & message,
    const std::string & joint_name) const
  {
    const auto iterator =
      std::find(message.name.begin(), message.name.end(), joint_name);
    return static_cast<std::size_t>(
      std::distance(message.name.begin(), iterator));
  }

  void joint_state_callback(
    const sensor_msgs::msg::JointState::SharedPtr message)
  {
    const rclcpp::Time received_time = this->now();
    last_joint_state_time_ = received_time;
    joint_state_received_ = true;

    const std::size_t left_index = find_joint(*message, left_joint_name_);
    const std::size_t right_index = find_joint(*message, right_joint_name_);

    if (
      left_index >= message->name.size() ||
      right_index >= message->name.size())
    {
      RCLCPP_WARN_THROTTLE(
        this->get_logger(), *this->get_clock(), 5000,
        "joint_states does not contain joints [%s, %s]",
        left_joint_name_.c_str(), right_joint_name_.c_str());
      return;
    }

    if (
      left_index >= message->position.size() ||
      right_index >= message->position.size())
    {
      RCLCPP_WARN_THROTTLE(
        this->get_logger(), *this->get_clock(), 5000,
        "joint_states has no position for both wheels");
      return;
    }

    const double left_position = message->position[left_index];
    const double right_position = message->position[right_index];
    if (
      !std::isfinite(left_position) ||
      !std::isfinite(right_position))
    {
      RCLCPP_WARN_THROTTLE(
        this->get_logger(), *this->get_clock(), 5000,
        "Ignoring non-finite wheel position");
      return;
    }

    const bool velocity_is_valid =
      left_index < message->velocity.size() &&
      right_index < message->velocity.size() &&
      std::isfinite(message->velocity[left_index]) &&
      std::isfinite(message->velocity[right_index]);
    const double left_velocity =
      velocity_is_valid ? message->velocity[left_index] : 0.0;
    const double right_velocity =
      velocity_is_valid ? message->velocity[right_index] : 0.0;

    rclcpp::Time sample_time(message->header.stamp);
    if (sample_time.nanoseconds() == 0) {
      sample_time = received_time;
    }

    if (!odometry_.update(
        left_position,
        right_position,
        left_velocity,
        right_velocity,
        velocity_is_valid,
        wheel_radius_,
        track_width_,
        sample_time.seconds()))
    {
      RCLCPP_WARN_THROTTLE(
        this->get_logger(), *this->get_clock(), 5000,
        "Ignoring joint_states sample with invalid or non-increasing timestamp");
      return;
    }

    publish_odometry(sample_time);
  }

  void publish_odometry(const rclcpp::Time & stamp)
  {
    tf2::Quaternion quaternion;
    quaternion.setRPY(0.0, 0.0, odometry_.yaw());

    nav_msgs::msg::Odometry message;
    message.header.stamp = stamp;
    message.header.frame_id = frame_id_;
    message.child_frame_id = child_frame_id_;
    message.pose.pose.position.x = odometry_.x();
    message.pose.pose.position.y = odometry_.y();
    message.pose.pose.orientation.x = quaternion.x();
    message.pose.pose.orientation.y = quaternion.y();
    message.pose.pose.orientation.z = quaternion.z();
    message.pose.pose.orientation.w = quaternion.w();
    message.pose.covariance[0] = 0.05;
    message.pose.covariance[7] = 0.05;
    message.pose.covariance[35] = 0.1;
    message.twist.twist.linear.x = odometry_.linear_velocity();
    message.twist.twist.angular.z = odometry_.angular_velocity();
    message.twist.covariance[0] = 0.04;
    message.twist.covariance[35] = 0.005;
    odometry_publisher_->publish(message);

    if (publish_tf_) {
      geometry_msgs::msg::TransformStamped transform;
      transform.header.stamp = stamp;
      transform.header.frame_id = frame_id_;
      transform.child_frame_id = child_frame_id_;
      transform.transform.translation.x = odometry_.x();
      transform.transform.translation.y = odometry_.y();
      transform.transform.rotation.x = quaternion.x();
      transform.transform.rotation.y = quaternion.y();
      transform.transform.rotation.z = quaternion.z();
      transform.transform.rotation.w = quaternion.w();
      tf_broadcaster_->sendTransform(transform);
    }
  }

  void check_data_timeout()
  {
    if (data_timeout_seconds_ <= 0.0) {
      return;
    }

    const double age = (this->now() - last_joint_state_time_).seconds();
    if (age > data_timeout_seconds_) {
      RCLCPP_WARN_THROTTLE(
        this->get_logger(), *this->get_clock(), 5000,
        "%s has not provided wheel feedback for %.1f seconds",
        joint_states_topic_.c_str(), age);
    }
  }

  void reset_odometry(
    const std_srvs::srv::Trigger::Request::SharedPtr request,
    std_srvs::srv::Trigger::Response::SharedPtr response)
  {
    (void)request;

    const double distance_from_origin =
      std::hypot(odometry_.x(), odometry_.y());
    if (distance_from_origin > 0.5) {
      RCLCPP_WARN(
        this->get_logger(),
        "Resetting %.2f m away from the odometry origin",
        distance_from_origin);
    }
    if (std::abs(odometry_.yaw()) > 0.5) {
      RCLCPP_WARN(
        this->get_logger(),
        "Resetting with yaw %.2f rad",
        odometry_.yaw());
    }

    odometry_.reset_pose();
    response->success = true;
    response->message = "Odometry was reset";
  }

  WheelOdometry odometry_;

  double wheel_radius_;
  double track_width_;
  double data_timeout_seconds_;
  bool publish_tf_;
  bool joint_state_received_ = false;
  std::string frame_id_;
  std::string child_frame_id_;
  std::string left_joint_name_;
  std::string right_joint_name_;
  std::string joint_states_topic_;
  rclcpp::Time last_joint_state_time_;

  rclcpp::Publisher<nav_msgs::msg::Odometry>::SharedPtr
    odometry_publisher_;
  rclcpp::Subscription<sensor_msgs::msg::JointState>::SharedPtr
    joint_state_subscription_;
  rclcpp::Service<std_srvs::srv::Trigger>::SharedPtr reset_service_;
  rclcpp::TimerBase::SharedPtr watchdog_timer_;
  std::unique_ptr<tf2_ros::TransformBroadcaster> tf_broadcaster_;
};

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<WheelOdometryNode>());
  rclcpp::shutdown();
  return 0;
}
