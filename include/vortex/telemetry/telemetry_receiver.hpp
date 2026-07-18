#pragma once

#include <boost/asio.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>

#include "vortex/telemetry/telemetry_protocol.hpp"

namespace vortex::telemetry {

struct TelemetryReceiverStatistics {
    std::uint64_t packets_received{};
    std::uint64_t bytes_received{};
    std::uint64_t malformed_packets{};
    std::uint64_t unsupported_packets{};
    std::uint64_t socket_errors{};
    std::uint64_t estimated_packets_lost{};
    std::uint64_t out_of_order_packets{};
};

class TelemetryReceiver {
public:
    using udp = boost::asio::ip::udp;

    template <typename T>
    using handler_type =
        std::function<void(std::uint64_t, const T&)>;

    TelemetryReceiver(
        boost::asio::io_context& io_context,
        udp::endpoint listen_endpoint
    );

    TelemetryReceiver(
        boost::asio::io_context& io_context,
        std::uint16_t listen_port
    );

    ~TelemetryReceiver();

    TelemetryReceiver(const TelemetryReceiver&) = delete;
    TelemetryReceiver& operator=(
        const TelemetryReceiver&
    ) = delete;

    TelemetryReceiver(TelemetryReceiver&&) noexcept =
        default;

    TelemetryReceiver& operator=(
        TelemetryReceiver&&
    ) noexcept = default;

    void start();
    void stop();

    template <detail::telemetry_message T>
    void set_handler(handler_type<T> handler)
    {
        if constexpr (std::is_same_v<T, PoseData>) {
            set_pose_handler(std::move(handler));
        } else if constexpr (
            std::is_same_v<T, ImuData>
        ) {
            set_imu_handler(std::move(handler));
        } else if constexpr (
            std::is_same_v<T, DvlData>
        ) {
            set_dvl_handler(std::move(handler));
        } else if constexpr (
            std::is_same_v<T, PressureData>
        ) {
            set_pressure_handler(std::move(handler));
        }
    }

    [[nodiscard]] TelemetryReceiverStatistics
    statistics() const noexcept;

private:
    struct State;

    void set_pose_handler(handler_type<PoseData> handler);
    void set_imu_handler(handler_type<ImuData> handler);
    void set_dvl_handler(handler_type<DvlData> handler);

    void set_pressure_handler(
        handler_type<PressureData> handler
    );

    std::shared_ptr<State> state_;
};

}  // namespace vortex::telemetry
