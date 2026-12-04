#pragma once

#include <cstdint>
#include <deque>
#include <string>
#include <vector>
#include <errno.h>

class UART {
public:
    std::deque<int> input;
    std::vector<std::string> output;
    int write_result = 0;

    void receive(const std::string& text)
    {
        for (unsigned char byte : text) {
            input.push_back(byte);
        }
    }

    int read_byte(uint8_t& byte)
    {
        if (input.empty()) {
            return -EAGAIN;
        }
        const int value = input.front();
        input.pop_front();
        if (value < 0) {
            return value;
        }
        byte = static_cast<uint8_t>(value);
        return 0;
    }

    int write(const uint8_t* data, size_t length)
    {
        if (write_result == 0) {
            output.emplace_back(reinterpret_cast<const char*>(data), length);
        }
        return write_result;
    }
};
