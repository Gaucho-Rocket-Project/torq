#include "control/igniter.hpp"

#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include <errno.h>

namespace gse::control {

int Igniter::initialize(const gpio_dt_spec& gpio)
{
    gpio_ = gpio;
    if (!gpio_is_ready_dt(&gpio_)) {
        return -ENODEV;
    }

    const int ret = gpio_pin_configure_dt(&gpio_, GPIO_OUTPUT_INACTIVE);
    if (ret != 0) {
        return ret;
    }

    pulse_end_.owner = this;
    k_work_init_delayable(&pulse_end_.work, pulseEnd);

    const k_spinlock_key_t key = k_spin_lock(&lock_);
    state_ = State::Off;
    initialized_ = true;
    k_spin_unlock(&lock_, key);
    return 0;
}

int Igniter::drive(bool on)
{
    return gpio_pin_set_dt(&gpio_, on ? 1 : 0);
}

Igniter::State Igniter::stateLocked() const
{
    if (state_ == State::Arming &&
        k_uptime_get() - arm_start_ms_ >= static_cast<int64_t>(arm_required_ms_)) {
        return State::Armed;
    }
    return state_;
}

Igniter::State Igniter::state() const
{
    const k_spinlock_key_t key = k_spin_lock(&lock_);
    const State state = stateLocked();
    k_spin_unlock(&lock_, key);
    return state;
}

uint32_t Igniter::armRemainingMs() const
{
    const k_spinlock_key_t key = k_spin_lock(&lock_);
    uint32_t remaining = 0;
    if (stateLocked() == State::Arming) {
        const int64_t elapsed = k_uptime_get() - arm_start_ms_;
        remaining = static_cast<uint32_t>(static_cast<int64_t>(arm_required_ms_) - elapsed);
    }
    k_spin_unlock(&lock_, key);
    return remaining;
}

int Igniter::arm(uint32_t countdown_ms)
{
    if (countdown_ms > MAX_ARM_MS) {
        return -EINVAL;
    }

    const k_spinlock_key_t key = k_spin_lock(&lock_);
    int ret = 0;
    if (!initialized_) {
        ret = -ENODEV;
    } else if (state_ == State::On || state_ == State::Pulse) {
        ret = -EBUSY;
    } else {
        ret = drive(false);
        if (ret == 0) {
            state_ = State::Arming;
            arm_start_ms_ = k_uptime_get();
            arm_required_ms_ = countdown_ms;
        }
    }
    k_spin_unlock(&lock_, key);
    return ret;
}

int Igniter::fire()
{
    const k_spinlock_key_t key = k_spin_lock(&lock_);
    int ret = 0;
    const State state = stateLocked();
    if (!initialized_) {
        ret = -ENODEV;
    } else if (state == State::Arming) {
        ret = -EAGAIN;
    } else if (state != State::Armed) {
        ret = -EPERM;
    } else {
        ret = drive(true);
        if (ret == 0) {
            state_ = State::On;
        } else {
            (void)drive(false);
            state_ = State::Off;
        }
    }
    k_spin_unlock(&lock_, key);
    return ret;
}

int Igniter::pulse(uint32_t duration_ms)
{
    const uint32_t ms = MIN(duration_ms, MAX_PULSE_MS);

    const k_spinlock_key_t key = k_spin_lock(&lock_);
    int ret = 0;
    if (!initialized_) {
        ret = -ENODEV;
    } else if (state_ != State::Off) {
        ret = -EBUSY;
    } else {
        ret = drive(true);
        if (ret == 0) {
            state_ = State::Pulse;
            (void)k_work_reschedule(&pulse_end_.work, K_MSEC(ms));
        } else {
            (void)drive(false);
        }
    }
    k_spin_unlock(&lock_, key);
    return ret;
}

int Igniter::safe()
{
    const k_spinlock_key_t key = k_spin_lock(&lock_);
    int ret = -ENODEV;
    if (initialized_) {
        (void)k_work_cancel_delayable(&pulse_end_.work);
        ret = drive(false);
        state_ = State::Off;
        arm_required_ms_ = 0;
    }
    k_spin_unlock(&lock_, key);
    return ret;
}

void Igniter::pulseEnd(k_work* work)
{
    k_work_delayable* delayable = k_work_delayable_from_work(work);
    WorkContext* context = CONTAINER_OF(delayable, WorkContext, work);
    Igniter* self = context->owner;

    const k_spinlock_key_t key = k_spin_lock(&self->lock_);
    if (self->state_ == State::Pulse) {
        (void)self->drive(false);
        self->state_ = State::Off;
    }
    k_spin_unlock(&self->lock_, key);
}

} // namespace gse::control
