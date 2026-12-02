#ifndef CONTROL_GSE_CONTROLLER_H
#define CONTROL_GSE_CONTROLLER_H

#include <stddef.h>
#include <stdint.h>
#include <zephyr/kernel.h>

#include "control/igniter.hpp"
#include "control/servo.hpp"

namespace gse::control {

/** @brief Operating mode, enforced on the board. Values match GSE_MODE in gse.xml. */
enum class Mode : uint8_t {
    Test = 0,  ///< FILL/SRV open-close and timed test pulses; no IGN arm/fire.
    Live = 1,  ///< FILL open-close, IGN arm/fire (fire opens SRV); no manual SRV, no test pulses.
};

/** @brief Valves with GSE roles. Values match GSE_VALVE in gse.xml. */
enum class Valve : uint8_t {
    Fill = 1,  ///< servo 2 (PE9)
    Srv = 2,   ///< servo 3 (PE11)
};

/** @brief Test pulse outputs. Values match GSE_TEST_OUTPUT in gse.xml. */
enum class TestOutput : uint8_t {
    Fill = 1,
    Srv = 2,
    Both = 3,
    Ign = 4,
};

/** @brief How a command ended. */
enum class Outcome : uint8_t {
    Accepted,
    Rejected,  ///< Interlock or busy: may succeed later (MAV_RESULT_TEMPORARILY_REJECTED).
    Denied,    ///< Wrong mode or bad parameter (MAV_RESULT_DENIED).
    Failed,    ///< Hardware error (MAV_RESULT_FAILED).
};

/** @brief Why a command was not accepted. Values match GSE_REJECT_REASON in gse.xml. */
enum class Reason : uint8_t {
    None = 0,
    WrongMode = 1,
    FillOpen = 2,
    SrvOpen = 3,
    IgnActive = 4,
    NotArmed = 5,
    Countdown = 6,
    Busy = 7,
    BadParam = 8,
    HwError = 9,
    ManagedServo = 10,
};

struct Result {
    Outcome outcome = Outcome::Accepted;
    Reason reason = Reason::None;

    bool accepted() const { return outcome == Outcome::Accepted; }
};

/** @brief Short operator text for a reason (logs, shell). */
const char* reasonText(Reason reason);

/**
 * @brief GSE actuator logic ported from the ESP-NOW vehicle.ino.
 *
 * Owns the FILL and SRV servos and the igniter: latched valve states, timed
 * test pulses, IGN arming and firing, the interlocks, and the TEST/LIVE mode.
 * Every command path (MAVLink, shell) goes through this class, so the rules
 * hold no matter where a command comes from.
 *
 * Interlocks (vehicle.ino):
 *  - FILL cannot open while SRV is open or IGN is arming/armed/on.
 *  - SRV cannot open while FILL is open or IGN is arming/armed.
 *  - IGN arm needs FILL and SRV closed; IGN fire needs FILL and SRV closed
 *    and the countdown finished, and opens SRV in the same step.
 *  - A test IGN pulse needs FILL and SRV closed.
 *  - Commands are refused while a timed test pulse runs, except
 *    IGN off, ALL OFF and SAFE, which cancel it.
 *
 * TEST/LIVE (enforced here, formerly only in the desktop app):
 *  - TEST: FILL and SRV open/close, test pulses. No IGN arm/fire.
 *  - LIVE: FILL open/close, IGN arm/fire. No manual SRV, no test pulses.
 *  - Changing mode performs ALL OFF first.
 *
 * Positions: closed = Servo::HOME_US (2500 us); open = the command's target
 * (500-2500 us) or DEFAULT_OPEN_US.
 */
class GseController {
public:
    static constexpr uint32_t DEFAULT_OPEN_US       = 2000;  // vehicle.ino DEFAULT_OPEN_US
    static constexpr uint32_t DEFAULT_SERVO_HOLD_MS = 500;   // ground.ino SERVO_HOLD_MS
    static constexpr uint32_t MAX_SERVO_HOLD_MS     = 5000;  // vehicle.ino MAX_SERVO_HOLD_MS

    /** Index into bsp::servos[] (GSE docs/HARDWARE.md roles). */
    static constexpr size_t FILL_SERVO_INDEX = 1;  // servo 2, PE9
    static constexpr size_t SRV_SERVO_INDEX  = 2;  // servo 3, PE11

    [[nodiscard]] int initialize(Servo& fill, Servo& srv, Igniter& igniter);

    Result setMode(Mode mode);
    Result valve(Valve valve, bool open, uint32_t target_us);
    Result testPulse(TestOutput output, uint32_t hold_ms, uint32_t fill_us, uint32_t srv_us);
    Result ignArm(uint32_t countdown_ms);
    Result ignFire(uint32_t srv_us);
    Result ignOff();
    Result allOff();

    /** @brief HCR-5100 safe state: FILL closed, SRV open (vent), IGN off and disarmed. */
    Result safe();

    /**
     * @brief May raw servo control (MAV_CMD_DO_SET_SERVO, shell) drive this servo?
     *
     * Denied for FILL and SRV (their state belongs to this class) and in LIVE.
     *
     * @param index Index into bsp::servos[].
     */
    Result checkRawServo(size_t index) const;

    Mode mode() const;

private:
    struct WorkContext {
        k_work_delayable work{};
        GseController* owner = nullptr;
    };

    static void holdEnd(k_work* work);

    bool busyLocked() const;
    Result applyServosLocked();
    Result allOffLocked();

    Servo* fill_ = nullptr;
    Servo* srv_ = nullptr;
    Igniter* igniter_ = nullptr;

    mutable k_mutex mutex_{};
    Mode mode_ = Mode::Test;
    bool fill_open_ = false;
    bool srv_open_ = false;
    uint32_t fill_open_us_ = DEFAULT_OPEN_US;
    uint32_t srv_open_us_ = DEFAULT_OPEN_US;
    bool servo_hold_ = false;
    WorkContext hold_end_{};
    bool initialized_ = false;
};

/** @brief The board's single controller instance. */
GseController& controller();

} // namespace gse::control

#endif // CONTROL_GSE_CONTROLLER_H
