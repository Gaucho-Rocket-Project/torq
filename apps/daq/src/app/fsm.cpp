#include "app/fsm.hpp"
#include "bsp.hpp"
#include "app/status_indicator.hpp"
#include "app/system_log.hpp"
#include <zephyr/logging/log.h>

#include "drivers/thermocouples.hpp"
#include "drivers/pressure.hpp"
#include "drivers/adxl345.hpp"

LOG_MODULE_REGISTER(daq_fsm, LOG_LEVEL_INF);

FSM::FSM(
    LED& led,
    UART& uart,
    k_mutex& tx_mutex,
    Thermocouples& thermocouples,
    PressureTransducers& pressure,
    ADXL345& accelerometer
)
    : led_(led),
      telemetry_(uart, tx_mutex),
      thermocouples_(thermocouples),
      pressure_(pressure),
      accelerometer_(accelerometer)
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
    last_error_ = 0;

    int ret = led_.init();
    if (ret == 0) {
        ret = status_indicator::initialize(led_);
    }

    if (ret < 0) {
        state_ = State::ERROR;
        last_error_ = ret;
        status_indicator::set_pattern(status_indicator::Pattern::SOLID);
    } else {
        state_ = State::IDLE;
        status_indicator::set_pattern(status_indicator::Pattern::RAPID);
    }

    smf_set_initial(
        &ctx_.smf,
        &states_[to_index(state_)]
    );

    if( last_error_ < 0) {
        if (state_ == State::IDLE) {
            fail(last_error_);
        }   
        return last_error_;
    }

    ret = telemetry_.start();

    if (ret < 0) {
        SYS_LOG_ERR("Telemetry initialization failed: %d", ret);
        fail(ret);
        return ret;
    }
    SYS_LOG_INF("Periodic telemetry started");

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
    using status_indicator::Pattern;
    using status_indicator::set_pattern;

    state_ = state;

    switch (state) {
    case State::IDLE:
    case State::STOPPING:
    case State::EJECTED:
        set_pattern(Pattern::RAPID);
        break;

    case State::LOGGING:
        set_pattern(Pattern::SLOW);
        break;

    case State::ERROR:
        set_pattern(Pattern::SOLID);
        break;
    }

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

int FSM::startup_fail(int error)
{
    last_error_ = error;
    state_ = State::ERROR;

    status_indicator::set_pattern(
        status_indicator::Pattern::SOLID
    );

    smf_set_initial(
        &ctx_.smf,
        &states_[to_index(State::ERROR)]
    );

    return error;
}

const struct smf_state FSM::states_[STATE_COUNT] = {
    SMF_CREATE_STATE(idle_entry, idle_run, nullptr, nullptr, nullptr), // IDLE
    SMF_CREATE_STATE(logging_entry, logging_run, nullptr, nullptr, nullptr), // LOGGING
    SMF_CREATE_STATE(nullptr, stopping_run, nullptr, nullptr, nullptr), // STOPPING
    SMF_CREATE_STATE(error_entry, error_run, nullptr, nullptr, nullptr), // ERROR
    // Remain unmounted until a new START_LOGGING event explicitly mounts a card.
    SMF_CREATE_STATE(nullptr, idle_run, nullptr, nullptr, nullptr) // EJECTED
};
