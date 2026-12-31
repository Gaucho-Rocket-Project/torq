#include "app/fsm_uart.hpp"
#include "app/fsm.hpp"
#include "uart.hpp"
#include "fake_eject.hpp"
#include "drivers/sd.hpp"
#include <cstring>

#include <cassert>
#include <cstdio>

struct Fixture {
    UART uart;
    k_mutex mutex;
    FSM fsm;
    FsmUart service{uart, mutex, fsm};

    void send(const std::string& frame)
    {
        uart.receive(frame);
        service.poll();
    }
};

int main()
{
    {
        Fixture f;
        auto& sd = storage::SDCard::instance();
        sd.snapshot.mounted = true;
        std::strcpy(sd.snapshot.session_directory, "/SD:/0123456789abcdef0123456789abcdef");
        f.send("10,REQUEST,NONE,START_LOGGING\n");
        f.send("11,REQUEST,NONE,STATUS\n");
        messaging::Status status;
        auto response = f.uart.output.back();
        assert(protocol::decode(response.data(), response.size(), status));
        assert(status.request_id == 11 && status.state == messaging::DaqState::IDLE);
        assert(status.sd_mounted && std::strcmp(status.folder, sd.snapshot.session_directory) == 0);
        assert(f.fsm.posted == 1);
        f.send("10,REQUEST,NONE,START_LOGGING\n");
        assert(f.uart.output.back() == "10,ACCEPTED,NONE\n");
        f.fsm.error = -5;
        f.fsm.current = FSM::State::ERROR;
        sd.snapshot = {};
        sd.snapshot.last_write_error = -19;
        f.send("11,REQUEST,NONE,STATUS\n"); // Same query ID returns fresh state.
        assert(f.uart.output.back() == "11,STATUS,ERROR,UNMOUNTED,NONE,-5,-19\n");
        f.service.update();
        assert(f.uart.output.back() == "10,FAILED,INTERNAL_ERROR\n");
        f.send("10,REQUEST,NONE,STATUS\n"); // ID collision cannot change replay cache.
        assert(f.uart.output.back() == "10,REJECTED,INVALID_REQUEST\n");
        sd.snapshot = {};
    }

    {
        Fixture f;
        f.send("42,REQUEST,NONE,START_");
        assert(f.fsm.posted == 0 && f.uart.output.empty());
        f.send("LOGGING\r\n");
        assert(f.fsm.posted == 1 && f.fsm.last_event == FSM::Event::START_LOGGING);
        assert(f.uart.output.back() == "42,ACCEPTED,NONE\n");
        f.service.update();
        assert(f.uart.output.size() == 1); // Still IDLE: not completed yet.

        f.send("42,REQUEST,NONE,START_LOGGING\n");
        assert(f.fsm.posted == 1 && f.uart.output.back() == "42,ACCEPTED,NONE\n");
        f.send("43,REQUEST,NONE,START_LOGGING\n");
        assert(f.fsm.posted == 1 && f.uart.output.back() == "43,REJECTED,INVALID_STATE\n");
        f.send("42,REQUEST,NONE,STOP_LOGGING\n");
        assert(f.uart.output.back() == "42,REJECTED,INVALID_REQUEST\n");

        f.fsm.current = FSM::State::LOGGING;
        f.service.update();
        assert(f.uart.output.back() == "42,COMPLETED,SUCCESS\n");
        f.send("42,REQUEST,NONE,START_LOGGING\n");
        assert(f.fsm.posted == 1 && f.uart.output.back() == "42,COMPLETED,SUCCESS\n");

        f.send("43,REQUEST,NONE,STOP_LOGGING\n");
        assert(f.fsm.posted == 2 && f.fsm.last_event == FSM::Event::STOP_LOGGING);
        assert(f.uart.output.back() == "43,ACCEPTED,NONE\n");
        f.fsm.current = FSM::State::STOPPING;
        const auto replies = f.uart.output.size();
        f.service.update();
        assert(f.uart.output.size() == replies);
        f.fsm.current = FSM::State::IDLE;
        f.service.update();
        assert(f.uart.output.back() == "43,COMPLETED,SUCCESS\n");
    }
    {
        Fixture f;
        f.send("1,REQUEST,NONE,STOP_LOGGING\n");
        assert(f.uart.output.back() == "1,REJECTED,INVALID_STATE\n");
        f.send("2,REQUEST,NONE\n");
        assert(f.uart.output.back() == "2,REJECTED,INVALID_REQUEST\n");
        const auto replies = f.uart.output.size();
        f.send("3,ACCEPTED,NONE\nRTC GET\n4,REQUEST,NONE,BAD\n");
        constexpr char embedded_null[] = "5,REQUEST,NONE,START_LOGGING\0bad\n";
        f.send(std::string(embedded_null, sizeof(embedded_null) - 1));
        assert(f.fsm.posted == 0 && f.uart.output.size() == replies);
    }
    {
        Fixture f;
        f.send("1,REQUEST,NONE,START_");
        f.uart.input.push_back(-EOVERFLOW);
        f.send("LOGGING\n");
        assert(f.fsm.posted == 0 && f.uart.output.empty());
        f.send(std::string(128, 'x') + "2,REQUEST,NONE,START_LOGGING\n");
        assert(f.fsm.posted == 0);
        f.send("3,REQUEST,NONE,START_LOGGING\n");
        assert(f.fsm.posted == 1 && f.uart.output.back() == "3,ACCEPTED,NONE\n");
    }
    {
        Fixture f;
        f.send("1,REQUEST,NONE,START_LOGGING\n2,REQUEST,NONE,START_LOGGING\n");
        assert(f.fsm.posted == 1 && f.uart.output.back() == "2,REJECTED,INVALID_STATE\n");
        // Entry failed even though the FSM has not transitioned to ERROR yet.
        f.fsm.current = FSM::State::LOGGING;
        f.fsm.error = -EIO;
        f.service.update();
        assert(f.uart.output.back() == "1,FAILED,INTERNAL_ERROR\n");
        f.send("1,REQUEST,NONE,START_LOGGING\n");
        assert(f.fsm.posted == 1 && f.uart.output.back() == "1,FAILED,INTERNAL_ERROR\n");
    }
    {
        Fixture f;
        f.fsm.post_result = -ENOMSG;
        f.send("1,REQUEST,NONE,START_LOGGING\n");
        assert(f.fsm.posted == 0 && f.uart.output.back() == "1,FAILED,INTERNAL_ERROR\n");
        f.fsm.post_result = 0;
        f.uart.write_result = -ENOSPC;
        f.send("1,REQUEST,NONE,START_LOGGING\n");
        assert(f.fsm.posted == 1);
        f.fsm.current = FSM::State::LOGGING;
        f.service.update();
        f.uart.write_result = 0;
        f.send("1,REQUEST,NONE,START_LOGGING\n");
        assert(f.fsm.posted == 1 && f.uart.output.back() == "1,COMPLETED,SUCCESS\n");
    }
    {
        Fixture f;
        f.fsm.current = FSM::State::ERROR;
        f.send("1,REQUEST,NONE,START_LOGGING\n");
        assert(f.fsm.posted == 0 && f.uart.output.back() == "1,REJECTED,INVALID_STATE\n");
        f.fsm.current = FSM::State::IDLE;
        f.fsm.error = -EIO;
        f.send("2,REQUEST,NONE,START_LOGGING\n");
        assert(f.fsm.posted == 0 && f.uart.output.back() == "2,REJECTED,INVALID_STATE\n");
    }
    for (const auto initial : {FSM::State::IDLE, FSM::State::LOGGING, FSM::State::EJECTED}) {
        Fixture f;
        f.fsm.current = initial;
        f.send("44,REQUEST,NONE,EJECT_SD\r\n");
        assert(f.fsm.posted == 1 && f.fsm.last_event == FSM::Event::EJECT_SD);
        assert(f.uart.output.back() == "44,ACCEPTED,NONE\n");

        // The event moves the real FSM to STOPPING, not directly to EJECTED.
        f.fsm.current = FSM::State::STOPPING;
        f.service.update();
        assert(f.uart.output.size() == 1);
        f.send("45,REQUEST,NONE,START_LOGGING\n");
        assert(f.uart.output.back() == "45,REJECTED,INVALID_STATE\n");
        f.send("44,REQUEST,NONE,EJECT_SD\n");
        assert(f.fsm.posted == 1 && f.uart.output.back() == "44,ACCEPTED,NONE\n");

        // Exercise the production stopping_run(), including its call order.
        fake_eject::reset();
        FSM::Context context{&f.fsm};
        FSM::stopping_run(&context);
        assert((fake_eject::calls == std::vector<fake_eject::Call>{
            fake_eject::Call::StopWorkers, fake_eject::Call::EjectCard}));
        assert(f.fsm.state() == FSM::State::EJECTED);
        f.service.update();
        assert(f.uart.output.back() == "44,COMPLETED,SUCCESS\n");

        f.send("44,REQUEST,NONE,EJECT_SD\n");
        assert(f.fsm.posted == 1 && f.uart.output.back() == "44,COMPLETED,SUCCESS\n");
        assert(fake_eject::calls.size() == 2);
        f.send("45,REQUEST,NONE,START_LOGGING\n");
        assert(f.fsm.posted == 2 && f.fsm.last_event == FSM::Event::START_LOGGING);
        assert(f.uart.output.back() == "45,ACCEPTED,NONE\n");
        f.fsm.current = FSM::State::LOGGING;
        f.service.update();
        assert(f.uart.output.back() == "45,COMPLETED,SUCCESS\n");
    }
    for (const bool stop_fails : {true, false}) {
        Fixture f;
        f.send("44,REQUEST,NONE,EJECT_SD\n");
        // Being idle before the event runs is not evidence of safe ejection.
        f.service.update();
        assert(f.uart.output.size() == 1);
        f.fsm.current = FSM::State::STOPPING;
        fake_eject::reset();
        if (stop_fails) {
            fake_eject::stop_result = -EAGAIN;
        } else {
            fake_eject::eject_result = -EIO;
        }
        FSM::Context context{&f.fsm};
        FSM::stopping_run(&context);
        assert(f.fsm.state() == FSM::State::ERROR);
        assert(f.fsm.last_error() == (stop_fails ? -EAGAIN : -EIO));
        assert(fake_eject::calls.size() == (stop_fails ? 1U : 2U));
        f.service.update();
        assert(f.uart.output.back() == "44,FAILED,INTERNAL_ERROR\n");
        f.send("44,REQUEST,NONE,EJECT_SD\n");
        assert(f.fsm.posted == 1 && f.uart.output.back() == "44,FAILED,INTERNAL_ERROR\n");
    }
    for (const auto state : {FSM::State::STOPPING, FSM::State::ERROR}) {
        Fixture f;
        f.fsm.current = state;
        f.send("44,REQUEST,NONE,EJECT_SD\n");
        assert(f.fsm.posted == 0 && f.uart.output.back() == "44,REJECTED,INVALID_STATE\n");
    }
    std::puts("All FSM UART tests passed");
}
