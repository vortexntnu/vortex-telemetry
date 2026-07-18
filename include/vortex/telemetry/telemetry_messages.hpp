#pragma once

#include <cstdint>
#include <variant>

namespace vortex::telemetry {

struct Vector3 {
    double x{};
    double y{};
    double z{};
};

struct Quaternion {
    double w{1.0};
    double x{};
    double y{};
    double z{};
};

struct PoseData {
    Vector3 position;
    Quaternion orientation;
};

struct ImuData {
    Vector3 angular_velocity_rad_s;
    Vector3 linear_acceleration_m_s2;
};

struct DvlData {
    Vector3 velocity_m_s;

    double altitude_m{};
    double velocity_quality{};

    bool velocity_valid{};
    bool altitude_valid{};
};

struct PressureData {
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
    PoseData,
    ImuData,
    DvlData,
    PressureData
>;

}  // namespace vortex::telemetry
