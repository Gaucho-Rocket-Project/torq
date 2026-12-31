#include "parser.hpp"

namespace protocol {

StreamParser::StreamParser(
    std::span<uint8_t> storage,
    uint8_t delimiter
) noexcept
    : storage_(storage),
      delimiter_(delimiter)
{
}

StreamResult StreamParser::push(uint8_t byte) noexcept
{
    if (complete_) {
        reset();
    }

    if (byte == delimiter_) {
        if (overflow_) {
            reset();
            return StreamResult::BUFFER_OVERFLOW;
        }

        if (length_ == 0) {
            return StreamResult::EMPTY_FRAME;
        }

        if (length_ >= storage_.size()) {
            reset();
            return StreamResult::BUFFER_OVERFLOW;
        }

        storage_[length_++] = byte;
        complete_ = true;

        return StreamResult::COMPLETE;
    }

    if (overflow_) {
        return StreamResult::INCOMPLETE;
    }

    if (length_ >= storage_.size()) {
        length_ = 0;
        overflow_ = true;

        return StreamResult::INCOMPLETE;
    }

    storage_[length_++] = byte;

    return StreamResult::INCOMPLETE;
}

std::span<const uint8_t> StreamParser::frame() const noexcept
{
    if (!complete_) {
        return {};
    }

    return storage_.first(length_);
}

std::size_t StreamParser::size() const noexcept
{
    return length_;
}

std::size_t StreamParser::capacity() const noexcept
{
    return storage_.size();
}

bool StreamParser::complete() const noexcept
{
    return complete_;
}

void StreamParser::reset() noexcept
{
    length_ = 0;
    complete_ = false;
    overflow_ = false;
}

} // namespace protocol