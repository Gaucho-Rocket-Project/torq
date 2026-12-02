#include "app/fsm.hpp"
#include "app/sensor_logging.hpp"
#include "drivers/sd.hpp"

#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(daq_fsm);

smf_state_result FSM::stopping_run(void* obj)
{
    auto& app = *context(obj).app;
    auto& sd = storage::SDCard::instance();

    LOG_INF("Stopping DAQ recording");

    int ret = sensor_logging::stop();

    if (ret < 0) {
        app.fail(ret);
        return SMF_EVENT_HANDLED;
    }

    ret = sd.flush();

    if (ret < 0) {
        app.fail(ret);
        return SMF_EVENT_HANDLED;
    }

    app.transition(State::IDLE);

    return SMF_EVENT_HANDLED;
}
