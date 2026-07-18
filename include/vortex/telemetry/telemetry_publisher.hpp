#pragma once

#include <boost/asio.hpp>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "vortex/telemetry/telemetry_protocol.hpp"

namespace vortex::telemetry {

struct telemetry_publisher_statistics {
    std::uint64_t packets_queued{};
    std::uint64_t packets_sent{};
    std::uint64_t packets_dropped{};
    std::uint64_t send_errors{};
    std::uint64_t bytes_sent{};
};

class telemetry_publisher {
public:
    using udp = boost::asio::ip::udp;

    telemetry_publisher(
        boost::asio::io_context& io_context,
        udp::endpoint destination,
        std::size_t maximum_queue_size = 256
    );

    telemetry_publisher(
        boost::asio::io_context& io_context,
        std::string_view destination_address,
        std::uint16_t destination_port,
        std::size_t maximum_queue_size = 256
    );

    ~telemetry_publisher();

    telemetry_publisher(const telemetry_publisher&) = delete;
    telemetry_publisher& operator=(
        const telemetry_publisher&
    ) = delete;

    telemetry_publisher(telemetry_publisher&&) noexcept =
        default;

    telemetry_publisher& operator=(
        telemetry_publisher&&
    ) noexcept = default;

    template <detail::telemetry_message T>
    void publish(
        std::uint64_t timestamp_ns,
        const T& message
    )
    {
        if (!state_) {
            return;
        }

        const auto sequence_number =
            next_sequence_number_.fetch_add(
                1,
                std::memory_order_relaxed
            );

        enqueue_packet(
            encode_packet(
                sequence_number,
                timestamp_ns,
                message
            )
        );
    }

    template <detail::telemetry_message T>
    void publish_now(const T& message)
    {
        publish(monotonic_time_ns(), message);
    }

    [[nodiscard]] telemetry_publisher_statistics
    statistics() const noexcept;

    [[nodiscard]] static std::uint64_t
    monotonic_time_ns() noexcept;

private:
    struct state;

    void enqueue_packet(std::vector<std::byte> packet);

    std::shared_ptr<state> state_;

    std::atomic<std::uint32_t>
        next_sequence_number_{0};
};

}  // namespace vortex::telemetry
