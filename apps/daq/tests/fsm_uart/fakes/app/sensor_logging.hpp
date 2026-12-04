#pragma once
#include "fake_eject.hpp"

namespace sensor_logging {
inline int stop()
{
    fake_eject::calls.push_back(fake_eject::Call::StopWorkers);
    return fake_eject::stop_result;
}
}
