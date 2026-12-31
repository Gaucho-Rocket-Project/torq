#ifndef PROTOCOL_PARSER_HPP
#define PROTOCOL_PARSER_HPP

#include <cstddef>
#include <cstdint>
#include <span>

namespace protocol {

enum class StreamResult : uint8_t {
    INCOMPLETE,
    COMPLETE,
    BUFFER_OVERFLOW,
    EMPTY_FRAME
};

/**
 * @brief Generic delimiter-based byte stream parser.
 *
 * Uses caller-owned storage and performs no dynamic allocation.
 * Completed frames include their terminating delimiter.
 * Does not interpret or validate the contents of a frame.
 */
class StreamParser {
public:
    explicit StreamParser(
        std::span<uint8_t> storage,
        uint8_t delimiter
    ) noexcept;

    /**
     * @brief Process a single byte.
     *
     * Any previously returned frame view must be consumed
     * before calling this function again.
     */
    [[nodiscard]] StreamResult push(uint8_t byte) noexcept;

    /**
     * @brief Return the currently available complete frame.
     *
     * The terminating delimiter is included.
     * Returns an empty span when no frame is available.
     */
    [[nodiscard]] std::span<const uint8_t> frame() const noexcept;

    /**
     * @brief Return the number of currently buffered bytes.
     *
     * Includes the delimiter when a frame is complete.
     */
    [[nodiscard]] std::size_t size() const noexcept;

    /**
     * @brief Return the maximum supported frame size.
     *
     * Capacity includes the terminating delimiter.
     */
    [[nodiscard]] std::size_t capacity() const noexcept;

    /**
     * @brief Determine whether a complete frame is available.
     */
    [[nodiscard]] bool complete() const noexcept;

    /**
     * @brief Clear all parser state.
     */
    void reset() noexcept;

private:
    std::span<uint8_t> storage_;
    uint8_t delimiter_;

    std::size_t length_ = 0;
    bool complete_ = false;
    bool overflow_ = false;
};

} // namespace protocol

#endif // PROTOCOL_PARSER_HPP
