#include "vortex/telemetry/telemetry_publisher.hpp"

#include <deque>
#include <stdexcept>
#include <utility>

namespace vortex::telemetry {

struct telemetry_publisher::state
    : public std::enable_shared_from_this<state> {
    state(
        boost::asio::io_context& io_context,
        udp::endpoint destination_endpoint,
        std::size_t queue_limit
    )
        : strand(boost::asio::make_strand(io_context)),
          socket(strand),
          destination(std::move(destination_endpoint)),
          maximum_queue_size(queue_limit)
    {
        if (maximum_queue_size == 0) {
            throw std::invalid_argument(
                "Telemetry queue size must be greater than zero"
            );
        }

        socket.open(destination.protocol());
    }

    void enqueue(std::vector<std::byte> packet)
    {
        auto self = shared_from_this();

        boost::asio::post(
            strand,
            [
                self,
                packet = std::move(packet)
            ]() mutable {
                if (self->stopped) {
                    return;
                }

                if (self->outgoing_packets.size() >=
                    self->maximum_queue_size) {
                    self->packets_dropped.fetch_add(
                        1,
                        std::memory_order_relaxed
                    );

                    return;
                }

                const bool send_in_progress =
                    !self->outgoing_packets.empty();

                self->outgoing_packets.push_back(
                    std::move(packet)
                );

                self->packets_queued.fetch_add(
                    1,
                    std::memory_order_relaxed
                );

                if (!send_in_progress) {
                    self->start_send();
                }
            }
        );
    }

    void start_send()
    {
        if (stopped || outgoing_packets.empty()) {
            return;
        }

        auto self = shared_from_this();

        socket.async_send_to(
            boost::asio::buffer(
                outgoing_packets.front()
            ),
            destination,
            boost::asio::bind_executor(
                strand,
                [
                    self
                ](
                    const boost::system::error_code& error,
                    std::size_t bytes_transferred
                ) {
                    if (error) {
                        self->send_errors.fetch_add(
                            1,
                            std::memory_order_relaxed
                        );
                    } else {
                        self->packets_sent.fetch_add(
                            1,
                            std::memory_order_relaxed
                        );

                        self->bytes_sent.fetch_add(
                            bytes_transferred,
                            std::memory_order_relaxed
                        );
                    }

                    self->outgoing_packets.pop_front();

                    if (!self->outgoing_packets.empty()) {
                        self->start_send();
                    }
                }
            )
        );
    }

    void stop()
    {
        auto self = shared_from_this();

        boost::asio::post(
            strand,
            [self]() {
                self->stopped = true;

                boost::system::error_code error;
                self->socket.cancel(error);
                self->socket.close(error);

                self->outgoing_packets.clear();
            }
        );
    }

    boost::asio::strand<
        boost::asio::io_context::executor_type
    > strand;

    udp::socket socket;
    udp::endpoint destination;

    std::deque<std::vector<std::byte>>
        outgoing_packets;

    std::size_t maximum_queue_size{};
    bool stopped{};

    std::atomic<std::uint64_t> packets_queued{0};
    std::atomic<std::uint64_t> packets_sent{0};
    std::atomic<std::uint64_t> packets_dropped{0};
    std::atomic<std::uint64_t> send_errors{0};
    std::atomic<std::uint64_t> bytes_sent{0};
};

telemetry_publisher::telemetry_publisher(
    boost::asio::io_context& io_context,
    udp::endpoint destination,
    std::size_t maximum_queue_size
)
    : state_(
          std::make_shared<state>(
              io_context,
              std::move(destination),
              maximum_queue_size
          )
      )
{
}

telemetry_publisher::telemetry_publisher(
    boost::asio::io_context& io_context,
    std::string_view destination_address,
    std::uint16_t destination_port,
    std::size_t maximum_queue_size
)
    : telemetry_publisher(
          io_context,
          udp::endpoint{
              boost::asio::ip::make_address(
                  std::string{destination_address}
              ),
              destination_port
          },
          maximum_queue_size
      )
{
}

telemetry_publisher::~telemetry_publisher()
{
    if (state_) {
        state_->stop();
    }
}

void telemetry_publisher::enqueue_packet(
    std::vector<std::byte> packet
)
{
    if (state_) {
        state_->enqueue(std::move(packet));
    }
}

telemetry_publisher_statistics
telemetry_publisher::statistics() const noexcept
{
    if (!state_) {
        return {};
    }

    return {
        .packets_queued =
            state_->packets_queued.load(
                std::memory_order_relaxed
            ),
        .packets_sent =
            state_->packets_sent.load(
                std::memory_order_relaxed
            ),
        .packets_dropped =
            state_->packets_dropped.load(
                std::memory_order_relaxed
            ),
        .send_errors =
            state_->send_errors.load(
                std::memory_order_relaxed
            ),
        .bytes_sent =
            state_->bytes_sent.load(
                std::memory_order_relaxed
            ),
    };
}

std::uint64_t
telemetry_publisher::monotonic_time_ns() noexcept
{
    const auto duration =
        std::chrono::steady_clock::now()
            .time_since_epoch();

    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<
            std::chrono::nanoseconds
        >(duration).count()
    );
}

}  // namespace vortex::telemetry
