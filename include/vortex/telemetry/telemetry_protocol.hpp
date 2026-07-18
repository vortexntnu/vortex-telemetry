#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>
#include <vector>

#include "vortex/telemetry/telemetry_messages.hpp"

namespace vortex::telemetry {

inline constexpr std::uint32_t protocol_magic = 0x54525856;
inline constexpr std::uint16_t protocol_version = 1;

inline constexpr std::size_t packet_header_size =
    sizeof(std::uint32_t) +  // Magic
    sizeof(std::uint16_t) +  // Version
    sizeof(std::uint16_t) +  // Message type
    sizeof(std::uint32_t) +  // Sequence number
    sizeof(std::uint64_t) +  // Timestamp
    sizeof(std::uint32_t);   // Payload size

enum class decode_error {
    none,
    packet_too_small,
    invalid_magic,
    unsupported_version,
    unknown_message_type,
    invalid_payload_size,
    malformed_payload,
};

struct decoded_packet {
    std::uint32_t sequence_number{};
    std::uint64_t timestamp_ns{};
    telemetry_message_variant message;
};

struct decode_result {
    std::optional<decoded_packet> packet;
    decode_error error{decode_error::none};

    [[nodiscard]] explicit operator bool() const noexcept
    {
        return packet.has_value();
    }
};

namespace detail {

class byte_writer {
public:
    explicit byte_writer(std::size_t initial_capacity = 128);

    void write_u8(std::uint8_t value);
    void write_u16(std::uint16_t value);
    void write_u32(std::uint32_t value);
    void write_u64(std::uint64_t value);
    void write_f64(double value);

    void write_bytes(std::span<const std::byte> bytes);

    [[nodiscard]] std::size_t size() const noexcept;

    [[nodiscard]] std::vector<std::byte> take_buffer();

private:
    std::vector<std::byte> buffer_;
};

class byte_reader {
public:
    explicit byte_reader(std::span<const std::byte> bytes);

    [[nodiscard]] bool read_u8(std::uint8_t& value);
    [[nodiscard]] bool read_u16(std::uint16_t& value);
    [[nodiscard]] bool read_u32(std::uint32_t& value);
    [[nodiscard]] bool read_u64(std::uint64_t& value);
    [[nodiscard]] bool read_f64(double& value);

    [[nodiscard]] bool read_bytes(
        std::size_t size,
        std::span<const std::byte>& output
    );

    [[nodiscard]] std::size_t remaining() const noexcept;

private:
    std::span<const std::byte> bytes_;
    std::size_t offset_{};
};

template <typename T>
struct message_codec;

template <>
struct message_codec<pose_data> {
    static constexpr message_type type = message_type::pose;

    static void encode(
        byte_writer& writer,
        const pose_data& message
    );

    [[nodiscard]] static bool decode(
        byte_reader& reader,
        pose_data& message
    );
};

template <>
struct message_codec<imu_data> {
    static constexpr message_type type = message_type::imu;

    static void encode(
        byte_writer& writer,
        const imu_data& message
    );

    [[nodiscard]] static bool decode(
        byte_reader& reader,
        imu_data& message
    );
};

template <>
struct message_codec<dvl_data> {
    static constexpr message_type type = message_type::dvl;

    static void encode(
        byte_writer& writer,
        const dvl_data& message
    );

    [[nodiscard]] static bool decode(
        byte_reader& reader,
        dvl_data& message
    );
};

template <>
struct message_codec<pressure_data> {
    static constexpr message_type type = message_type::pressure;

    static void encode(
        byte_writer& writer,
        const pressure_data& message
    );

    [[nodiscard]] static bool decode(
        byte_reader& reader,
        pressure_data& message
    );
};

template <typename T>
concept telemetry_message =
    requires(
        byte_writer& writer,
        byte_reader& reader,
        const T& input,
        T& output
    ) {
        {
            message_codec<T>::type
        } -> std::convertible_to<message_type>;

        {
            message_codec<T>::encode(writer, input)
        } -> std::same_as<void>;

        {
            message_codec<T>::decode(reader, output)
        } -> std::same_as<bool>;
    };

}  // namespace detail

template <detail::telemetry_message T>
[[nodiscard]] std::vector<std::byte> encode_packet(
    std::uint32_t sequence_number,
    std::uint64_t timestamp_ns,
    const T& message
)
{
    detail::byte_writer payload_writer;
    detail::message_codec<T>::encode(
        payload_writer,
        message
    );

    auto payload = payload_writer.take_buffer();

    detail::byte_writer packet_writer{
        packet_header_size + payload.size()
    };

    packet_writer.write_u32(protocol_magic);
    packet_writer.write_u16(protocol_version);

    packet_writer.write_u16(
        static_cast<std::uint16_t>(
            detail::message_codec<T>::type
        )
    );

    packet_writer.write_u32(sequence_number);
    packet_writer.write_u64(timestamp_ns);

    packet_writer.write_u32(
        static_cast<std::uint32_t>(payload.size())
    );

    packet_writer.write_bytes(payload);

    return packet_writer.take_buffer();
}

[[nodiscard]] decode_result decode_packet(
    std::span<const std::byte> packet
);

[[nodiscard]] const char* to_string(
    decode_error error
) noexcept;

}  // namespace vortex::telemetry
