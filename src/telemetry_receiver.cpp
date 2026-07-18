#include "vortex/telemetry/telemetry_receiver.hpp"

#include <array>
#include <cstdint>
#include <utility>
#include <variant>

namespace vortex::telemetry {

namespace {

constexpr std::size_t maximum_datagram_size = 2048;

}  // namespace

struct TelemetryReceiver::State
    : public std::enable_shared_from_this<State> {
    State(
        boost::asio::io_context& io_context,
        udp::endpoint listen_endpoint
    )
        : strand(boost::asio::make_strand(io_context)),
          socket(strand)
    {
        socket.open(listen_endpoint.protocol());
        socket.set_option(
            boost::asio::socket_base::reuse_address{
                true
            }
        );
        socket.bind(listen_endpoint);
    }

    void start()
    {
        auto self = shared_from_this();

        boost::asio::post(
            strand,
            [self]() {
                if (self->running) {
                    return;
                }

                self->running = true;
                self->start_receive();
            }
        );
    }

    void stop()
    {
        auto self = shared_from_this();

        boost::asio::post(
            strand,
            [self]() {
                self->running = false;

                boost::system::error_code error;
                self->socket.cancel(error);
                self->socket.close(error);
            }
        );
    }

    void start_receive()
    {
        if (!running) {
            return;
        }

        auto self = shared_from_this();

        socket.async_receive_from(
            boost::asio::buffer(receive_buffer),
            sender_endpoint,
            boost::asio::bind_executor(
                strand,
                [
                    self
                ](
                    const boost::system::error_code& error,
                    std::size_t bytes_received
                ) {
                    self->handle_receive(
                        error,
                        bytes_received
                    );
                }
            )
        );
    }

    void handle_receive(
        const boost::system::error_code& error,
        std::size_t bytes_received
    )
    {
        if (!running) {
            return;
        }

        if (error) {
            if (error != boost::asio::error::operation_aborted) {
                socket_errors.fetch_add(
                    1,
                    std::memory_order_relaxed
                );
            }

            if (socket.is_open()) {
                start_receive();
            }

            return;
        }

        packets_received.fetch_add(
            1,
            std::memory_order_relaxed
        );

        bytes_received_total.fetch_add(
            bytes_received,
            std::memory_order_relaxed
        );

        const auto packet_bytes =
            std::span<const std::byte>{
                receive_buffer.data(),
                bytes_received
            };

        const auto result = decode_packet(packet_bytes);

        if (!result) {
            if (result.error ==
                    decode_error::unsupported_version ||
                result.error ==
                    decode_error::unknown_message_type) {
                unsupported_packets.fetch_add(
                    1,
                    std::memory_order_relaxed
                );
            } else {
                malformed_packets.fetch_add(
                    1,
                    std::memory_order_relaxed
                );
            }

            start_receive();
            return;
        }

        process_sequence_number(
            result.packet->sequence_number
        );

        dispatch(*result.packet);

        start_receive();
    }

    void process_sequence_number(
        std::uint32_t sequence_number
    )
    {
        if (!has_expected_sequence) {
            expected_sequence = sequence_number + 1;
            has_expected_sequence = true;
            return;
        }

        if (sequence_number == expected_sequence) {
            ++expected_sequence;
            return;
        }

        const auto signed_difference =
            static_cast<std::int32_t>(
                sequence_number - expected_sequence
            );

        if (signed_difference > 0) {
            estimated_packets_lost.fetch_add(
                static_cast<std::uint64_t>(
                    signed_difference
                ),
                std::memory_order_relaxed
            );

            expected_sequence = sequence_number + 1;
        } else {
            out_of_order_packets.fetch_add(
                1,
                std::memory_order_relaxed
            );
        }
    }

    void dispatch(const DecodedPacket& packet)
    {
        std::visit(
            [
                this,
                timestamp_ns = packet.timestamp_ns
            ](const auto& message) {
                using message_t =
                    std::decay_t<decltype(message)>;

                if constexpr (
                    std::is_same_v<message_t, PoseData>
                ) {
                    if (pose_handler) {
                        pose_handler(
                            timestamp_ns,
                            message
                        );
                    }
                } else if constexpr (
                    std::is_same_v<message_t, ImuData>
                ) {
                    if (imu_handler) {
                        imu_handler(
                            timestamp_ns,
                            message
                        );
                    }
                } else if constexpr (
                    std::is_same_v<message_t, DvlData>
                ) {
                    if (dvl_handler) {
                        dvl_handler(
                            timestamp_ns,
                            message
                        );
                    }
                } else if constexpr (
                    std::is_same_v<
                        message_t,
                        PressureData
                    >
                ) {
                    if (pressure_handler) {
                        pressure_handler(
                            timestamp_ns,
                            message
                        );
                    }
                }
            },
            packet.message
        );
    }

    boost::asio::strand<
        boost::asio::io_context::executor_type
    > strand;

    udp::socket socket;
    udp::endpoint sender_endpoint;

    std::array<std::byte, maximum_datagram_size>
        receive_buffer{};

    bool running{};
    bool has_expected_sequence{};
    std::uint32_t expected_sequence{};

    handler_type<PoseData> pose_handler;
    handler_type<ImuData> imu_handler;
    handler_type<DvlData> dvl_handler;
    handler_type<PressureData> pressure_handler;

    std::atomic<std::uint64_t> packets_received{0};
    std::atomic<std::uint64_t> bytes_received_total{0};
    std::atomic<std::uint64_t> malformed_packets{0};
    std::atomic<std::uint64_t> unsupported_packets{0};
    std::atomic<std::uint64_t> socket_errors{0};

    std::atomic<std::uint64_t>
        estimated_packets_lost{0};

    std::atomic<std::uint64_t>
        out_of_order_packets{0};
};

TelemetryReceiver::TelemetryReceiver(
    boost::asio::io_context& io_context,
    udp::endpoint listen_endpoint
)
    : state_(
          std::make_shared<State>(
              io_context,
              std::move(listen_endpoint)
          )
      )
{
}

TelemetryReceiver::TelemetryReceiver(
    boost::asio::io_context& io_context,
    std::uint16_t listen_port
)
    : TelemetryReceiver(
          io_context,
          udp::endpoint{
              udp::v4(),
              listen_port
          }
      )
{
}

TelemetryReceiver::~TelemetryReceiver()
{
    if (state_) {
        state_->stop();
    }
}

void TelemetryReceiver::start()
{
    if (state_) {
        state_->start();
    }
}

void TelemetryReceiver::stop()
{
    if (state_) {
        state_->stop();
    }
}

void TelemetryReceiver::set_pose_handler(
    handler_type<PoseData> handler
)
{
    if (!state_) {
        return;
    }

    auto state = state_;

    boost::asio::post(
        state->strand,
        [
            state,
            handler = std::move(handler)
        ]() mutable {
            state->pose_handler = std::move(handler);
        }
    );
}

void TelemetryReceiver::set_imu_handler(
    handler_type<ImuData> handler
)
{
    if (!state_) {
        return;
    }

    auto state = state_;

    boost::asio::post(
        state->strand,
        [
            state,
            handler = std::move(handler)
        ]() mutable {
            state->imu_handler = std::move(handler);
        }
    );
}

void TelemetryReceiver::set_dvl_handler(
    handler_type<DvlData> handler
)
{
    if (!state_) {
        return;
    }

    auto state = state_;

    boost::asio::post(
        state->strand,
        [
            state,
            handler = std::move(handler)
        ]() mutable {
            state->dvl_handler = std::move(handler);
        }
    );
}

void TelemetryReceiver::set_pressure_handler(
    handler_type<PressureData> handler
)
{
    if (!state_) {
        return;
    }

    auto state = state_;

    boost::asio::post(
        state->strand,
        [
            state,
            handler = std::move(handler)
        ]() mutable {
            state->pressure_handler =
                std::move(handler);
        }
    );
}

TelemetryReceiverStatistics
TelemetryReceiver::statistics() const noexcept
{
    if (!state_) {
        return {};
    }

    return {
        .packets_received =
            state_->packets_received.load(
                std::memory_order_relaxed
            ),

        .bytes_received =
            state_->bytes_received_total.load(
                std::memory_order_relaxed
            ),

        .malformed_packets =
            state_->malformed_packets.load(
                std::memory_order_relaxed
            ),

        .unsupported_packets =
            state_->unsupported_packets.load(
                std::memory_order_relaxed
            ),

        .socket_errors =
            state_->socket_errors.load(
                std::memory_order_relaxed
            ),

        .estimated_packets_lost =
            state_->estimated_packets_lost.load(
                std::memory_order_relaxed
            ),

        .out_of_order_packets =
            state_->out_of_order_packets.load(
                std::memory_order_relaxed
            ),
    };
}

}  // namespace vortex::telemetry
