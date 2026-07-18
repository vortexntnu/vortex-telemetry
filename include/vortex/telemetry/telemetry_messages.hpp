#pragma once

#include <cstdint>
#include <variant>

namespace vortex::telemetry {

struct vector3 {
    double x{};
    double y{};
    double z{};
};

struct quaternion {
    double w{1.0};
    double x{};
    double y{};
    double z{};
};

struct pose_data {
    vector3 position;
    quaternion orientation;
};

struct imu_data {
    vector3 angular_velocity_rad_s;
    vector3 linear_acceleration_m_s2;
};

struct dvl_data {
    vector3 velocity_m_s;

    double altitude_m{};
    double velocity_quality{};

    bool velocity_valid{};
    bool altitude_valid{};
};

struct pressure_data {
    double pressure_pa{};
    double temperature_c{};
    double depth_m{};
};

enum class message_type : std::uint16_t {
    pose = 1,
    imu = 2,
    dvl = 3,
    pressure = 4,
};

using telemetry_message_variant = std::variant<
    pose_data,
    imu_data,
    dvl_data,
    pressure_data
>;

}  // namespace vortex::telemetry
