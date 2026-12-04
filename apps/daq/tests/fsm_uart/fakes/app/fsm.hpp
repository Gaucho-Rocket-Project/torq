#pragma once
#include <zephyr/smf.h>

// Control the externally observable FSM outcome independently of the service.
class FSM {
public:
    enum class State { IDLE, LOGGING, STOPPING, ERROR, EJECTED };
    enum class Event { START_LOGGING, STOP_LOGGING, EJECT_SD };

    State current = State::IDLE;
    int error = 0;
    int post_result = 0;
    unsigned posted = 0;
    Event last_event = Event::STOP_LOGGING;

    State state() const { return current; }
    int last_error() const { return error; }
    int post(Event event)
    {
        if (post_result == 0) {
            ++posted;
            last_event = event;
        }
        return post_result;
    }

    // Minimal FSM context for testing the production STOPPING handler.
    struct Context { FSM* app; };
    static Context& context(void* obj) { return *static_cast<Context*>(obj); }
    void fail(int code) { error = code; current = State::ERROR; }
    void transition(State state) { current = state; }
    static smf_state_result stopping_run(void* obj);
};
