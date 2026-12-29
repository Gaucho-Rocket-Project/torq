#ifndef PROTOCOL_SERIALIZATION_HPP
#define PROTOCOL_SERIALIZATION_HPP

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <limits>
#include <span>

namespace protocol {

// ============================================================
// BinaryWriter
// ============================================================

class BinaryWriter {
public:
    explicit BinaryWriter(std::span<uint8_t> buffer) 
        : buffer_(buffer) {}

    template<typename T>
    bool write(T value)
    {
        static_assert(
            std::is_integral_v<T>,
            "BinaryWriter requires an integral type"
        );

        static_assert(
            !std::is_same_v<T, bool>,
            "Serialize bool explicitly as uint8_t"
        );

        if (!good_ || remaining() < sizeof(T)) {
            good_ = false;
            return false;
        }

        using U = std::make_unsigned_t<T>;

        U raw = static_cast<U>(value);

        for (size_t i = 0; i < sizeof(T); ++i) {
            buffer_[position_++] =
                static_cast<uint8_t>(raw & 0xFF);

            if constexpr (sizeof(T) > 1) {
                raw >>= 8;
            }
        }

        return true;
    }

    size_t size() const
    {
        return position_;
    }

    size_t capacity() const
    {
        return buffer_.size();
    }

    size_t remaining() const
    {
        return buffer_.size() - position_;
    }

    bool good() const
    {
        return good_;
    }

    std::span<const uint8_t> written() const
    {
        return buffer_.first(position_);
    }

private:
    std::span<uint8_t> buffer_;
    size_t position_{0};
    bool good_{true};
};

// ============================================================
// BinaryReader
// ============================================================

class BinaryReader {
public:
    explicit BinaryReader(std::span<const uint8_t> buffer) 
        : buffer_(buffer) {}

    template<typename T>
    bool read(T& value)
    {
        static_assert(
            std::is_integral_v<T>,
            "BinaryReader requires an integral type"
        );

        static_assert(
            !std::is_same_v<T, bool>,
            "Deserialize bool explicitly as uint8_t"
        );

        if (!good_ || remaining() < sizeof(T)) {
            good_ = false;
            return false;
        }

        using U = std::make_unsigned_t<T>;

        U raw = 0;

        for (size_t i = 0; i < sizeof(T); ++i) {
            raw |= static_cast<U>(
                static_cast<U>(buffer_[position_++])
                << (8 * i)
            );
        }

        value = static_cast<T>(raw);

        return true;
    }

    size_t position() const
    {
        return position_;
    }

    size_t remaining() const
    {
        return buffer_.size() - position_;
    }

    bool good() const
    {
        return good_;
    }

    std::span<const uint8_t> unread() const
    {
        return buffer_.subspan(position_);
    }

private:
    std::span<const uint8_t> buffer_;
    size_t position_{0};
    bool good_{true};
};

} // namespace protocol

#endif // PROTOCOL_SERIALIZATION_HPP