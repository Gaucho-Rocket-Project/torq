#ifndef APP_STATUS_INDICATOR_H
#define APP_STATUS_INDICATOR_H

#include <stdint.h>

class LED;

namespace status_indicator {

enum class Pattern : uint8_t {
    RAPID,
    SLOW,
    SOLID
};

/**
 * @brief Initialize the status indicator.
 *
 * The LED driver must already be initialized.
 *
 * @param led Reference to the LED driver.
 * @return 0 on success, negative errno on failure.
 */
int initialize(LED& led);

/**
 * @brief Change the active LED pattern.
 *
 * This operation is nonblocking.
 *
 * @param pattern Desired LED pattern.
 */
void set_pattern(Pattern pattern);

} // namespace status_indicator

#endif // APP_STATUS_INDICATOR_H