// Host tests for the RTC calendar parser used by the RTC driver.
#include "drivers/utils/utc_time.hpp"

#include <cassert>
#include <stdio.h>
#include <initializer_list>

int main()
{
    // Compare every possible date in the supported range to the host's UTC
    // calendar, including leap days, weekdays, and year boundaries.
    for (int year = 2000; year <= 2099; ++year) {
        for (int month = 1; month <= 12; ++month) {
            for (int day = 1; day <= 31; ++day) {
                tm expected{};
                expected.tm_year = year - 1900;
                expected.tm_mon = month - 1;
                expected.tm_mday = day;
                expected.tm_hour = 23;
                expected.tm_min = 59;
                expected.tm_sec = 59;
                const time_t epoch = timegm(&expected);
                assert(epoch != -1);
                const bool valid = expected.tm_mon == month - 1 && expected.tm_mday == day;
                char text[32];
                snprintf(text, sizeof(text), "%04d-%02d-%02dT23:59:59Z", year, month, day);
                tm parsed{};
                assert(rtc_clock::parse_utc(text, parsed) == valid);
                if (valid) {
                    assert(parsed.tm_wday == expected.tm_wday);
                    assert(parsed.tm_yday == expected.tm_yday);
                    assert(timegm(&parsed) == epoch);
                }
            }
        }
    }

    for (const char* bad : {"", "1999-12-31T23:59:59Z", "2100-01-01T00:00:00Z",
                           "2026-00-01T00:00:00Z", "2026-13-01T00:00:00Z",
                           "2026-01-00T00:00:00Z", "2026-01-01T24:00:00Z",
                           "2026-01-01T00:60:00Z", "2026-01-01T00:00:60Z",
                           "2026-01-01T00:00:00", "2026-01-01T00:00:00Zx",
                           "2026-01-01 00:00:00Z", "2026-01-01T00:00:00z",
                           "2026-01-01T00:00:00+00:00", "202a-01-01T00:00:00Z"}) {
        tm parsed{};
        assert(!rtc_clock::parse_utc(bad, parsed));
    }

}
