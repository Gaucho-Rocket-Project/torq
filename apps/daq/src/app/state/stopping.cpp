#include "app/fsm.hpp"
#include "app/sensor_logging.hpp"
#include "drivers/sd.hpp"

#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(daq_fsm);

smf_state_result FSM::stopping_run(void* obj)
{
    auto& app = *context(obj).app;
    auto& sd = storage::SDCard::instance();

    LOG_INF("Stopping DAQ recording before SD eject");

    int ret = sensor_logging::stop();

    if (ret < 0) {
        app.fail(ret);
        return SMF_EVENT_HANDLED;
    }

    // stop() waits for acquisition workers. eject() drains queued records,
    // syncs and closes both files, then unmounts under the storage mutex.
    ret = sd.eject();

    if (ret < 0) {
        app.fail(ret);
        return SMF_EVENT_HANDLED;
    }

    LOG_INF("SD card ejected; safe to remove");
    app.transition(State::EJECTED);

    return SMF_EVENT_HANDLED;
}
