#ifndef PROTOCOLS_UTIL_HPP
#define PROTOCOLS_UTIL_HPP

#include <cstdio>
#include <cstdlib>

#define CHECK(condition)                              \
    do {                                              \
        if (!(condition)) {                           \
            std::fprintf(stderr,                      \
                         "[ FAIL ] %s:%d: %s\n",      \
                         __FILE__,                    \
                         __LINE__,                    \
                         #condition);                 \
            std::abort();                             \
        }                                             \
    } while (false)

namespace testing {

inline void run_test(
    const char* name,
    void (*test)())
{
    std::printf("[ RUN  ] %s\n", name);

    test();

    std::printf("[ PASS ] %s\n", name);
}

} // namespace testing

#endif // PROTOCOLS_UTIL_HPP