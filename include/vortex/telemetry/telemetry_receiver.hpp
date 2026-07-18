#pragma once

#include <boost/asio.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>

#include "vortex/telemetry/telemetry_protocol.hpp"

namespace vortex::telemetry {

struct telemetry_receiver_statistics {
    std::uint64_t packets_received{};
    std::uint64_t bytes_received{};
    std::uint64_t malformed_packets{};
    std::uint64_t unsupported_packets{};
    std::uint64_t socket_errors{};
    std::uint64_t estimated_packets_lost{};
    std::uint64_t out_of_order_packets{};
};

class telemetry_receiver {
public:
    using udp = boost::asio::ip::udp;

    template <typename T>
    using handler_type =
        std::function<void(std::uint64_t, const T&)>;

    telemetry_receiver(
        boost::asio::io_context& io_context,
        udp::endpoint listen_endpoint
    );

    telemetry_receiver(
        boost::asio::io_context& io_context,
        std::uint16_t listen_port
    );

    ~telemetry_receiver();

    telemetry_receiver(const telemetry_receiver&) = delete;
    telemetry_receiver& operator=(
        const telemetry_receiver&
    ) = delete;

    telemetry_receiver(telemetry_receiver&&) noexcept =
        default;

    telemetry_receiver& operator=(
        telemetry_receiver&&
    ) noexcept = default;

    void start();
    void stop();

    template <detail::telemetry_message T>
    void set_handler(handler_type<T> handler)
    {
        if constexpr (std::is_same_v<T, pose_data>) {
            set_pose_handler(std::move(handler));
        } else if constexpr (
            std::is_same_v<T, imu_data>
        ) {
            set_imu_handler(std::move(handler));
        } else if constexpr (
            std::is_same_v<T, dvl_data>
        ) {
            set_dvl_handler(std::move(handler));
        } else if constexpr (
            std::is_same_v<T, pressure_data>
        ) {
            set_pressure_handler(std::move(handler));
        }
    }

    [[nodiscard]] telemetry_receiver_statistics
    statistics() const noexcept;

private:
    struct state;

    void set_pose_handler(handler_type<pose_data> handler);
    void set_imu_handler(handler_type<imu_data> handler);
    void set_dvl_handler(handler_type<dvl_data> handler);

    void set_pressure_handler(
        handler_type<pressure_data> handler
    );

    std::shared_ptr<state> state_;
};

}  // namespace vortex::telemetry
