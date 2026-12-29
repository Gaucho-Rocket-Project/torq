#ifndef PROTOCOL_SERIALIZATION_HPP
#define PROTOCOL_SERIALIZATION_HPP

#include <stdint.h>
#include <stddef.h>
#include <type_traits>
#include <limits>

namespace protocol {

// ============================================================
// BinaryWriter
// ============================================================

class BinaryWriter {
public:
    BinaryWriter(uint8_t* buffer, size_t capacity)
        : buffer_(buffer),
          capacity_(capacity),
          position_(0),
          good_(buffer != nullptr || capacity == 0) {}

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
        return capacity_;
    }

    size_t remaining() const
    {
        return capacity_ - position_;
    }

    bool good() const
    {
        return good_;
    }

private:
    uint8_t* buffer_;
    size_t capacity_;
    size_t position_;
    bool good_;
};

// ============================================================
// BinaryReader
// ============================================================

class BinaryReader {
public:
    BinaryReader(const uint8_t* buffer, size_t length)
        : buffer_(buffer),
          length_(length),
          position_(0),
          good_(buffer != nullptr || length == 0) {}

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

        if constexpr (std::is_signed_v<T>) {
            constexpr U signed_max =
                static_cast<U>(std::numeric_limits<T>::max());

            if (raw > signed_max) {
                value = static_cast<T>(
                    -1 - static_cast<T>(
                        std::numeric_limits<U>::max() - raw
                    )
                );
            } else {
                value = static_cast<T>(raw);
            }
        } else {
            value = raw;
        }

        return true;
    }

    size_t position() const
    {
        return position_;
    }

    size_t remaining() const
    {
        return length_ - position_;
    }

    bool good() const
    {
        return good_;
    }

private:
    const uint8_t* buffer_;
    size_t length_;
    size_t position_;
    bool good_;
};

} // namespace protocol

#endif // PROTOCOL_SERIALIZATION_HPP