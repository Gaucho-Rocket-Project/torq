#include "app/fsm.hpp"
#include "app/system_log.hpp"
#include "drivers/sd.hpp"

void FSM::error_entry(void* obj)
{
    auto& app = *context(obj).app;
    SYS_LOG_ERR("DAQ entered ERROR state: %d", app.last_error_);
}

smf_state_result FSM::error_run(void* obj)
{
    (void)obj;
    return SMF_EVENT_HANDLED;
}