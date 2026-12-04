#include "app/fsm.hpp"
#include "app/sensor_logging.hpp"
#include "drivers/sd.hpp"

#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(daq_fsm);

void FSM::logging_entry(void* obj)
{
    auto& app = *context(obj).app;
    auto& sd = storage::SDCard::instance();

    app.last_error_ = 0;

    int ret = sd.mount();

    if (ret < 0) {
        app.last_error_ = ret;
        return;
    }

    ret = sensor_logging::start();

    if (ret < 0) {
        app.last_error_ = ret;
        return;
    }

    LOG_INF("DAQ entered LOGGING state");
}

smf_state_result FSM::logging_run(void* obj)
{
    auto& app = *context(obj).app;
    if (app.last_error_ < 0) {
        app.fail(app.last_error_);
        return SMF_EVENT_HANDLED;
    }

    Event event;
    if (!app.next_event(event)) {
        return SMF_EVENT_HANDLED;
    }

    if (event == Event::EJECT_SD) {
        app.transition(State::STOPPING);
    } else if (event == Event::STOP_LOGGING) {
        const int ret = sensor_logging::stop();

        if (ret < 0) {
            app.fail(ret);
            return SMF_EVENT_HANDLED;
        }
        LOG_INF("DAQ recording stopped");
        app.transition(State::IDLE);
    }

    return SMF_EVENT_HANDLED;
}
