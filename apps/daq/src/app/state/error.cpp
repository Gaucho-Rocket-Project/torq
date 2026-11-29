#include "app/fsm.hpp"

#include "drivers/sd.hpp"

#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(daq_fsm);

void FSM::error_entry(void* obj)
{
    auto& app = *context(obj).app;
    LOG_ERR("DAQ entered ERROR state: %d", app.last_error_);
}

smf_state_result FSM::error_run(void* obj)
{
    (void)obj;
    return SMF_EVENT_HANDLED;
}