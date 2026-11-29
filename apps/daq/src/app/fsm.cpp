#include "app/fsm.hpp"

#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(daq_fsm, LOG_LEVEL_INF);

FSM::FSM(LED& led) : led_(led)
{
    ctx_.app = this;

    k_msgq_init(
        &event_queue_,
        event_buffer_,
        sizeof(Event),
        EVENT_QUEUE_SIZE
    );
}

FSM::Context& FSM::context(void* obj)
{
    return *static_cast<Context*>(obj);
}

int FSM::start()
{
    state_ = State::IDLE;
    last_error_ = 0;

    smf_set_initial(
        &ctx_.smf,
        &states_[to_index(State::IDLE)]
    );

    const int ret = led_.init();

    if (ret < 0) {
        fail(ret);
        return ret;
    }

    return 0;
}

int FSM::step()
{
    return smf_run_state(&ctx_.smf);
}

int FSM::post(Event event)
{
    return k_msgq_put(
        &event_queue_,
        &event,
        K_NO_WAIT
    );
}

bool FSM::next_event(Event& event)
{
    return k_msgq_get(
        &event_queue_,
        &event,
        K_NO_WAIT
    ) == 0;
}

FSM::State FSM::state() const
{
    return state_;
}

int FSM::last_error() const
{
    return last_error_;
}

bool FSM::is_logging() const
{
    return state_ == State::LOGGING;
}

void FSM::transition(State state)
{
    state_ = state;

    smf_set_state(
        &ctx_.smf,
        &states_[to_index(state)]
    );
}

void FSM::fail(int error)
{
    last_error_ = error;
    transition(State::ERROR);
}

const struct smf_state FSM::states_[STATE_COUNT] = {
    SMF_CREATE_STATE(idle_entry, idle_run, nullptr, nullptr, nullptr), // IDLE
    SMF_CREATE_STATE(logging_entry, logging_run, nullptr, nullptr, nullptr), // LOGGING
    SMF_CREATE_STATE(nullptr, stopping_run, nullptr, nullptr, nullptr), // STOPPING
    SMF_CREATE_STATE(error_entry, error_run, nullptr, nullptr, nullptr) // ERROR
};