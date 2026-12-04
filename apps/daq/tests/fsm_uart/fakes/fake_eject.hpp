#pragma once
#include <vector>

namespace fake_eject {
enum class Call { StopWorkers, EjectCard };
inline std::vector<Call> calls;
inline int stop_result = 0;
inline int eject_result = 0;

inline void reset()
{
    calls.clear();
    stop_result = 0;
    eject_result = 0;
}
}
