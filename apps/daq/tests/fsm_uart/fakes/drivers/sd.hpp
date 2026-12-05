#pragma once
#include "fake_eject.hpp"

namespace storage {
struct BufferStatus {
    bool mounted = false;
    char session_directory[40]{};
    int last_write_error = 0;
};
class SDCard {
public:
    BufferStatus snapshot{};
    BufferStatus status() { return snapshot; }
    static SDCard& instance() { static SDCard card; return card; }
    int eject()
    {
        fake_eject::calls.push_back(fake_eject::Call::EjectCard);
        return fake_eject::eject_result;
    }
};
}
