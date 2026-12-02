#include "control/gse_controller.hpp"

#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <errno.h>

LOG_MODULE_REGISTER(gse_control, LOG_LEVEL_INF);

namespace gse::control {

namespace {

constexpr Result ok() { return {Outcome::Accepted, Reason::None}; }
constexpr Result rejected(Reason reason) { return {Outcome::Rejected, reason}; }
constexpr Result denied(Reason reason) { return {Outcome::Denied, reason}; }
constexpr Result failed() { return {Outcome::Failed, Reason::HwError}; }

/** 0 -> default; otherwise must be a valid servo pulse width. */
bool resolveTarget(uint32_t target_us, uint32_t& out)
{
    if (target_us == 0) {
        out = GseController::DEFAULT_OPEN_US;
        return true;
    }
    if (target_us < Servo::MIN_US || target_us > Servo::MAX_US) {
        return false;
    }
    out = target_us;
    return true;
}

class Lock {
public:
    explicit Lock(k_mutex& mutex) : mutex_(mutex) { k_mutex_lock(&mutex_, K_FOREVER); }
    ~Lock() { k_mutex_unlock(&mutex_); }
    Lock(const Lock&) = delete;
    Lock& operator=(const Lock&) = delete;

private:
    k_mutex& mutex_;
};

GseController instance;

} // namespace

GseController& controller()
{
    return instance;
}

const char* reasonText(Reason reason)
{
    switch (reason) {
    case Reason::None:         return "ok";
    case Reason::WrongMode:    return "not allowed in this TEST/LIVE mode";
    case Reason::FillOpen:     return "interlock: FILL is open";
    case Reason::SrvOpen:      return "interlock: SRV is open";
    case Reason::IgnActive:    return "interlock: IGN is arming, armed or on";
    case Reason::NotArmed:     return "IGN is not armed";
    case Reason::Countdown:    return "IGN arm countdown still running";
    case Reason::Busy:         return "test pulse running";
    case Reason::BadParam:     return "bad parameter";
    case Reason::HwError:      return "hardware error";
    case Reason::ManagedServo: return "servo has a GSE role: use the valve commands";
    }
    return "?";
}

int GseController::initialize(Servo& fill, Servo& srv, Igniter& igniter)
{
    if (initialized_) {
        return -EALREADY;
    }
    k_mutex_init(&mutex_);
    fill_ = &fill;
    srv_ = &srv;
    igniter_ = &igniter;
    hold_end_.owner = this;
    k_work_init_delayable(&hold_end_.work, holdEnd);

    Lock lock(mutex_);
    initialized_ = true;
    mode_ = Mode::Test;                      // boot mode, as the ESP-NOW desktop app
    const Result result = allOffLocked();
    if (!result.accepted()) {
        return -EIO;
    }
    LOG_INF("GSE controller ready: TEST mode, FILL/SRV closed, IGN off");
    return 0;
}

Mode GseController::mode() const
{
    Lock lock(mutex_);
    return mode_;
}

bool GseController::busyLocked() const
{
    return servo_hold_ || igniter_->state() == Igniter::State::Pulse;
}

Result GseController::applyServosLocked()
{
    const int fill_ret = fill_->setPulseWidth(fill_open_ ? fill_open_us_ : Servo::HOME_US);
    const int srv_ret = srv_->setPulseWidth(srv_open_ ? srv_open_us_ : Servo::HOME_US);
    if (fill_ret != 0 || srv_ret != 0) {
        LOG_ERR("Servo PWM failed (FILL %d, SRV %d)", fill_ret, srv_ret);
        return failed();
    }
    return ok();
}

Result GseController::allOffLocked()
{
    (void)k_work_cancel_delayable(&hold_end_.work);
    servo_hold_ = false;
    fill_open_ = false;
    srv_open_ = false;
    const int ign_ret = igniter_->safe();
    const Result servos = applyServosLocked();
    if (ign_ret != 0) {
        LOG_ERR("IGN off failed: %d", ign_ret);
        return failed();
    }
    return servos;
}

Result GseController::setMode(Mode mode)
{
    Lock lock(mutex_);
    if (!initialized_) {
        return failed();
    }
    if (mode != Mode::Test && mode != Mode::Live) {
        return denied(Reason::BadParam);
    }
    if (mode == mode_) {
        return ok();
    }
    const Result result = allOffLocked();   // switching modes always starts from ALL OFF
    mode_ = mode;
    LOG_INF("Mode %s (ALL OFF applied)", mode == Mode::Live ? "LIVE" : "TEST");
    return result;
}

Result GseController::valve(Valve valve, bool open, uint32_t target_us)
{
    Lock lock(mutex_);
    if (!initialized_) {
        return failed();
    }
    if (valve != Valve::Fill && valve != Valve::Srv) {
        return denied(Reason::BadParam);
    }
    if (valve == Valve::Srv && mode_ == Mode::Live) {
        return denied(Reason::WrongMode);   // LIVE: SRV opens only with IGN fire
    }
    if (busyLocked()) {
        return rejected(Reason::Busy);
    }

    if (!open) {
        if (valve == Valve::Fill) {
            fill_open_ = false;
        } else {
            srv_open_ = false;
        }
        return applyServosLocked();
    }

    uint32_t us = 0;
    if (!resolveTarget(target_us, us)) {
        return denied(Reason::BadParam);
    }

    const Igniter::State ign = igniter_->state();
    if (valve == Valve::Fill) {
        if (srv_open_) {
            return rejected(Reason::SrvOpen);
        }
        if (ign != Igniter::State::Off) {
            return rejected(Reason::IgnActive);
        }
        fill_open_ = true;
        fill_open_us_ = us;
    } else {
        if (fill_open_) {
            return rejected(Reason::FillOpen);
        }
        if (ign == Igniter::State::Arming || ign == Igniter::State::Armed) {
            return rejected(Reason::IgnActive);
        }
        srv_open_ = true;
        srv_open_us_ = us;
    }
    return applyServosLocked();
}

Result GseController::testPulse(TestOutput output, uint32_t hold_ms, uint32_t fill_us,
                                uint32_t srv_us)
{
    Lock lock(mutex_);
    if (!initialized_) {
        return failed();
    }
    if (mode_ != Mode::Test) {
        return denied(Reason::WrongMode);
    }
    if (busyLocked()) {
        return rejected(Reason::Busy);
    }

    if (output == TestOutput::Ign) {
        if (fill_open_) {
            return rejected(Reason::FillOpen);
        }
        if (srv_open_) {
            return rejected(Reason::SrvOpen);
        }
        const Result off = allOffLocked();   // clears any arming, as vehicle.ino
        if (!off.accepted()) {
            return off;
        }
        const uint32_t ms = hold_ms == 0 ? Igniter::DEFAULT_PULSE_MS : hold_ms;
        const int ret = igniter_->pulse(ms);   // capped at Igniter::MAX_PULSE_MS
        if (ret != 0) {
            LOG_ERR("IGN test pulse failed: %d", ret);
            return failed();
        }
        LOG_INF("Test IGN pulse %u ms", static_cast<unsigned>(MIN(ms, Igniter::MAX_PULSE_MS)));
        return ok();
    }

    if (output != TestOutput::Fill && output != TestOutput::Srv && output != TestOutput::Both) {
        return denied(Reason::BadParam);
    }
    uint32_t fill_target = 0;
    uint32_t srv_target = 0;
    if (!resolveTarget(fill_us, fill_target) || !resolveTarget(srv_us, srv_target)) {
        return denied(Reason::BadParam);
    }
    const uint32_t ms = MIN(hold_ms == 0 ? DEFAULT_SERVO_HOLD_MS : hold_ms, MAX_SERVO_HOLD_MS);

    // A test pulse starts from ALL OFF (vehicle.ino clears the latched state).
    const Result off = allOffLocked();
    if (!off.accepted()) {
        return off;
    }
    const bool pulse_fill = output == TestOutput::Fill || output == TestOutput::Both;
    const bool pulse_srv = output == TestOutput::Srv || output == TestOutput::Both;
    const int fill_ret = pulse_fill ? fill_->setPulseWidth(fill_target) : 0;
    const int srv_ret = pulse_srv ? srv_->setPulseWidth(srv_target) : 0;
    if (fill_ret != 0 || srv_ret != 0) {
        (void)applyServosLocked();
        LOG_ERR("Test pulse PWM failed (FILL %d, SRV %d)", fill_ret, srv_ret);
        return failed();
    }
    servo_hold_ = true;
    (void)k_work_reschedule(&hold_end_.work, K_MSEC(ms));
    LOG_INF("Test pulse %s for %u ms", output == TestOutput::Both ? "FILL+SRV"
                                       : pulse_fill ? "FILL" : "SRV",
            static_cast<unsigned>(ms));
    return ok();
}

Result GseController::ignArm(uint32_t countdown_ms)
{
    Lock lock(mutex_);
    if (!initialized_) {
        return failed();
    }
    if (mode_ != Mode::Live) {
        return denied(Reason::WrongMode);
    }
    if (busyLocked()) {
        return rejected(Reason::Busy);
    }
    if (fill_open_) {
        return rejected(Reason::FillOpen);
    }
    if (srv_open_) {
        return rejected(Reason::SrvOpen);
    }
    if (igniter_->state() == Igniter::State::On) {
        return rejected(Reason::IgnActive);
    }
    const uint32_t ms = countdown_ms == 0 ? Igniter::DEFAULT_ARM_MS : countdown_ms;
    const int ret = igniter_->arm(ms);
    if (ret == -EINVAL) {
        return denied(Reason::BadParam);
    }
    if (ret != 0) {
        LOG_ERR("IGN arm failed: %d", ret);
        return failed();
    }
    LOG_INF("IGN arming, countdown %u ms", static_cast<unsigned>(ms));
    return ok();
}

Result GseController::ignFire(uint32_t srv_us)
{
    Lock lock(mutex_);
    if (!initialized_) {
        return failed();
    }
    if (mode_ != Mode::Live) {
        return denied(Reason::WrongMode);
    }
    if (fill_open_) {
        return rejected(Reason::FillOpen);
    }
    if (srv_open_) {
        return rejected(Reason::SrvOpen);
    }
    const Igniter::State ign = igniter_->state();
    if (ign == Igniter::State::Arming) {
        return rejected(Reason::Countdown);
    }
    if (ign != Igniter::State::Armed) {
        return rejected(Reason::NotArmed);
    }
    uint32_t us = 0;
    if (!resolveTarget(srv_us, us)) {
        return denied(Reason::BadParam);
    }

    // One command applies both outputs, so no separate command can be lost
    // between opening SRV and ignition (vehicle.ino CMD_IGN_ON).
    srv_open_ = true;
    srv_open_us_ = us;
    const Result servos = applyServosLocked();
    if (!servos.accepted()) {
        (void)igniter_->safe();
        return servos;
    }
    const int ret = igniter_->fire();
    if (ret != 0) {
        LOG_ERR("IGN fire failed: %d", ret);
        (void)igniter_->safe();
        return failed();
    }
    LOG_WRN("IGN ON + SRV OPEN (%u us)", static_cast<unsigned>(us));
    return ok();
}

Result GseController::ignOff()
{
    Lock lock(mutex_);
    if (!initialized_) {
        return failed();
    }
    const int ret = igniter_->safe();   // also ends a test IGN pulse; SRV is left as it is
    if (ret != 0) {
        LOG_ERR("IGN off failed: %d", ret);
        return failed();
    }
    LOG_INF("IGN OFF");
    return ok();
}

Result GseController::allOff()
{
    Lock lock(mutex_);
    if (!initialized_) {
        return failed();
    }
    LOG_INF("ALL OFF");
    return allOffLocked();
}

Result GseController::safe()
{
    Lock lock(mutex_);
    if (!initialized_) {
        return failed();
    }
    (void)k_work_cancel_delayable(&hold_end_.work);
    servo_hold_ = false;
    const int ign_ret = igniter_->safe();
    fill_open_ = false;
    srv_open_ = true;                       // vent the vehicle (HCR-5100 failsafe)
    srv_open_us_ = DEFAULT_OPEN_US;
    const Result servos = applyServosLocked();
    LOG_WRN("SAFE: FILL closed, SRV open (vent), IGN off");
    if (ign_ret != 0) {
        LOG_ERR("IGN off failed: %d", ign_ret);
        return failed();
    }
    return servos;
}

Result GseController::checkRawServo(size_t index) const
{
    Lock lock(mutex_);
    if (index == FILL_SERVO_INDEX || index == SRV_SERVO_INDEX) {
        return denied(Reason::ManagedServo);
    }
    if (mode_ == Mode::Live) {
        return denied(Reason::WrongMode);
    }
    return ok();
}

void GseController::holdEnd(k_work* work)
{
    k_work_delayable* delayable = k_work_delayable_from_work(work);
    WorkContext* context = CONTAINER_OF(delayable, WorkContext, work);
    GseController* self = context->owner;

    Lock lock(self->mutex_);
    if (!self->servo_hold_) {
        return;
    }
    self->servo_hold_ = false;
    (void)self->applyServosLocked();        // back to the latched (closed) positions
    LOG_INF("Test pulse done: servos back at home");
}

} // namespace gse::control
