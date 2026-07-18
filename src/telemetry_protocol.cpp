#include "vortex/telemetry/telemetry_protocol.hpp"

#include <bit>
#include <limits>
#include <utility>

namespace vortex::telemetry {

namespace {

void encode_vector3(
    detail::byte_writer& writer,
    const vector3& value
)
{
    writer.write_f64(value.x);
    writer.write_f64(value.y);
    writer.write_f64(value.z);
}

bool decode_vector3(
    detail::byte_reader& reader,
    vector3& value
)
{
    return reader.read_f64(value.x) &&
           reader.read_f64(value.y) &&
           reader.read_f64(value.z);
}

void encode_quaternion(
    detail::byte_writer& writer,
    const quaternion& value
)
{
    writer.write_f64(value.w);
    writer.write_f64(value.x);
    writer.write_f64(value.y);
    writer.write_f64(value.z);
}

bool decode_quaternion(
    detail::byte_reader& reader,
    quaternion& value
)
{
    return reader.read_f64(value.w) &&
           reader.read_f64(value.x) &&
           reader.read_f64(value.y) &&
           reader.read_f64(value.z);
}

template <typename T>
decode_result decode_typed_payload(
    std::uint32_t sequence_number,
    std::uint64_t timestamp_ns,
    std::span<const std::byte> payload
)
{
    detail::byte_reader reader{payload};

    T message{};

    if (!detail::message_codec<T>::decode(reader, message)) {
        return {
            .packet = std::nullopt,
            .error = decode_error::malformed_payload,
        };
    }

    if (reader.remaining() != 0) {
        return {
            .packet = std::nullopt,
            .error = decode_error::invalid_payload_size,
        };
    }

    return {
        .packet = decoded_packet{
            .sequence_number = sequence_number,
            .timestamp_ns = timestamp_ns,
            .message = std::move(message),
        },
        .error = decode_error::none,
    };
}

}  // namespace

namespace detail {

byte_writer::byte_writer(std::size_t initial_capacity)
{
    buffer_.reserve(initial_capacity);
}

void byte_writer::write_u8(std::uint8_t value)
{
    buffer_.push_back(static_cast<std::byte>(value));
}

void byte_writer::write_u16(std::uint16_t value)
{
    buffer_.push_back(
        static_cast<std::byte>(value & 0xFFU)
    );

    buffer_.push_back(
        static_cast<std::byte>((value >> 8U) & 0xFFU)
    );
}

void byte_writer::write_u32(std::uint32_t value)
{
    for (std::uint32_t shift = 0; shift < 32; shift += 8) {
        buffer_.push_back(
            static_cast<std::byte>(
                (value >> shift) & 0xFFU
            )
        );
    }
}

void byte_writer::write_u64(std::uint64_t value)
{
    for (std::uint32_t shift = 0; shift < 64; shift += 8) {
        buffer_.push_back(
            static_cast<std::byte>(
                (value >> shift) & 0xFFU
            )
        );
    }
}

void byte_writer::write_f64(double value)
{
    static_assert(
        sizeof(double) == sizeof(std::uint64_t)
    );

    write_u64(
        std::bit_cast<std::uint64_t>(value)
    );
}

void byte_writer::write_bytes(
    std::span<const std::byte> bytes
)
{
    buffer_.insert(
        buffer_.end(),
        bytes.begin(),
        bytes.end()
    );
}

std::size_t byte_writer::size() const noexcept
{
    return buffer_.size();
}

std::vector<std::byte> byte_writer::take_buffer()
{
    return std::move(buffer_);
}

byte_reader::byte_reader(
    std::span<const std::byte> bytes
)
    : bytes_(bytes)
{
}

bool byte_reader::read_u8(std::uint8_t& value)
{
    if (remaining() < 1) {
        return false;
    }

    value = std::to_integer<std::uint8_t>(
        bytes_[offset_]
    );

    ++offset_;
    return true;
}

bool byte_reader::read_u16(std::uint16_t& value)
{
    if (remaining() < 2) {
        return false;
    }

    value =
        static_cast<std::uint16_t>(
            std::to_integer<std::uint8_t>(
                bytes_[offset_]
            )
        ) |
        static_cast<std::uint16_t>(
            std::to_integer<std::uint8_t>(
                bytes_[offset_ + 1]
            )
        ) << 8U;

    offset_ += 2;
    return true;
}

bool byte_reader::read_u32(std::uint32_t& value)
{
    if (remaining() < 4) {
        return false;
    }

    value = 0;

    for (std::uint32_t byte_index = 0;
         byte_index < 4;
         ++byte_index) {
        value |=
            static_cast<std::uint32_t>(
                std::to_integer<std::uint8_t>(
                    bytes_[offset_ + byte_index]
                )
            ) << (byte_index * 8U);
    }

    offset_ += 4;
    return true;
}

bool byte_reader::read_u64(std::uint64_t& value)
{
    if (remaining() < 8) {
        return false;
    }

    value = 0;

    for (std::uint32_t byte_index = 0;
         byte_index < 8;
         ++byte_index) {
        value |=
            static_cast<std::uint64_t>(
                std::to_integer<std::uint8_t>(
                    bytes_[offset_ + byte_index]
                )
            ) << (byte_index * 8U);
    }

    offset_ += 8;
    return true;
}

bool byte_reader::read_f64(double& value)
{
    std::uint64_t bits{};

    if (!read_u64(bits)) {
        return false;
    }

    value = std::bit_cast<double>(bits);
    return true;
}

bool byte_reader::read_bytes(
    std::size_t size,
    std::span<const std::byte>& output
)
{
    if (remaining() < size) {
        return false;
    }

    output = bytes_.subspan(offset_, size);
    offset_ += size;

    return true;
}

std::size_t byte_reader::remaining() const noexcept
{
    return bytes_.size() - offset_;
}

void message_codec<pose_data>::encode(
    byte_writer& writer,
    const pose_data& message
)
{
    encode_vector3(writer, message.position);
    encode_quaternion(writer, message.orientation);
}

bool message_codec<pose_data>::decode(
    byte_reader& reader,
    pose_data& message
)
{
    return decode_vector3(reader, message.position) &&
           decode_quaternion(reader, message.orientation);
}

void message_codec<imu_data>::encode(
    byte_writer& writer,
    const imu_data& message
)
{
    encode_vector3(
        writer,
        message.angular_velocity_rad_s
    );

    encode_vector3(
        writer,
        message.linear_acceleration_m_s2
    );
}

bool message_codec<imu_data>::decode(
    byte_reader& reader,
    imu_data& message
)
{
    return decode_vector3(
               reader,
               message.angular_velocity_rad_s
           ) &&
           decode_vector3(
               reader,
               message.linear_acceleration_m_s2
           );
}

void message_codec<dvl_data>::encode(
    byte_writer& writer,
    const dvl_data& message
)
{
    encode_vector3(writer, message.velocity_m_s);

    writer.write_f64(message.altitude_m);
    writer.write_f64(message.velocity_quality);

    writer.write_u8(
        static_cast<std::uint8_t>(
            message.velocity_valid
        )
    );

    writer.write_u8(
        static_cast<std::uint8_t>(
            message.altitude_valid
        )
    );
}

bool message_codec<dvl_data>::decode(
    byte_reader& reader,
    dvl_data& message
)
{
    std::uint8_t velocity_valid{};
    std::uint8_t altitude_valid{};

    if (!decode_vector3(reader, message.velocity_m_s) ||
        !reader.read_f64(message.altitude_m) ||
        !reader.read_f64(message.velocity_quality) ||
        !reader.read_u8(velocity_valid) ||
        !reader.read_u8(altitude_valid)) {
        return false;
    }

    if (velocity_valid > 1 || altitude_valid > 1) {
        return false;
    }

    message.velocity_valid = velocity_valid != 0;
    message.altitude_valid = altitude_valid != 0;

    return true;
}

void message_codec<pressure_data>::encode(
    byte_writer& writer,
    const pressure_data& message
)
{
    writer.write_f64(message.pressure_pa);
    writer.write_f64(message.temperature_c);
    writer.write_f64(message.depth_m);
}

bool message_codec<pressure_data>::decode(
    byte_reader& reader,
    pressure_data& message
)
{
    return reader.read_f64(message.pressure_pa) &&
           reader.read_f64(message.temperature_c) &&
           reader.read_f64(message.depth_m);
}

}  // namespace detail

decode_result decode_packet(
    std::span<const std::byte> packet
)
{
    if (packet.size() < packet_header_size) {
        return {
            .packet = std::nullopt,
            .error = decode_error::packet_too_small,
        };
    }

    detail::byte_reader reader{packet};

    std::uint32_t magic{};
    std::uint16_t version{};
    std::uint16_t raw_message_type{};
    std::uint32_t sequence_number{};
    std::uint64_t timestamp_ns{};
    std::uint32_t payload_size{};

    if (!reader.read_u32(magic) ||
        !reader.read_u16(version) ||
        !reader.read_u16(raw_message_type) ||
        !reader.read_u32(sequence_number) ||
        !reader.read_u64(timestamp_ns) ||
        !reader.read_u32(payload_size)) {
        return {
            .packet = std::nullopt,
            .error = decode_error::packet_too_small,
        };
    }

    if (magic != protocol_magic) {
        return {
            .packet = std::nullopt,
            .error = decode_error::invalid_magic,
        };
    }

    if (version != protocol_version) {
        return {
            .packet = std::nullopt,
            .error = decode_error::unsupported_version,
        };
    }

    if (payload_size != reader.remaining()) {
        return {
            .packet = std::nullopt,
            .error = decode_error::invalid_payload_size,
        };
    }

    std::span<const std::byte> payload;

    if (!reader.read_bytes(payload_size, payload)) {
        return {
            .packet = std::nullopt,
            .error = decode_error::invalid_payload_size,
        };
    }

    const auto type =
        static_cast<message_type>(raw_message_type);

    switch (type) {
    case message_type::pose:
        return decode_typed_payload<pose_data>(
            sequence_number,
            timestamp_ns,
            payload
        );

    case message_type::imu:
        return decode_typed_payload<imu_data>(
            sequence_number,
            timestamp_ns,
            payload
        );

    case message_type::dvl:
        return decode_typed_payload<dvl_data>(
            sequence_number,
            timestamp_ns,
            payload
        );

    case message_type::pressure:
        return decode_typed_payload<pressure_data>(
            sequence_number,
            timestamp_ns,
            payload
        );

    default:
        return {
            .packet = std::nullopt,
            .error = decode_error::unknown_message_type,
        };
    }
}

const char* to_string(decode_error error) noexcept
{
    switch (error) {
    case decode_error::none:
        return "none";

    case decode_error::packet_too_small:
        return "packet too small";

    case decode_error::invalid_magic:
        return "invalid magic";

    case decode_error::unsupported_version:
        return "unsupported protocol version";

    case decode_error::unknown_message_type:
        return "unknown message type";

    case decode_error::invalid_payload_size:
        return "invalid payload size";

    case decode_error::malformed_payload:
        return "malformed payload";
    }

    return "unknown decode error";
}

}  // namespace vortex::telemetry
