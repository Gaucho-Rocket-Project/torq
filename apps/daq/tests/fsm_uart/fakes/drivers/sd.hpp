#pragma once
#include "fake_eject.hpp"

namespace storage {
class SDCard {
public:
    static SDCard& instance() { static SDCard card; return card; }
    int eject()
    {
        fake_eject::calls.push_back(fake_eject::Call::EjectCard);
        return fake_eject::eject_result;
    }
};
}
