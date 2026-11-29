#include "app/fsm.hpp"

#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(daq_fsm);

void FSM::idle_entry(void* obj)
{
    (void)obj;

    LOG_INF("DAQ entered IDLE state");
}

smf_state_result FSM::idle_run(void* obj)
{
    auto& app = *context(obj).app;

    Event event;

    if (!app.next_event(event)) {
        return SMF_EVENT_HANDLED;
    }

    if(event == Event::START_LOGGING) {
        app.transition(State::LOGGING);
    }

    return SMF_EVENT_HANDLED;
}