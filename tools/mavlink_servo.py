from pymavlink import mavutil
import threading
import time

# UDP relay configuration
RELAY_IP = "127.0.0.1"
# Relay forwards STM32 messages to this port
LOCAL_RX_PORT = 14600
# Relay receives ground station messages on this port
RELAY_TX_PORT = 14601

# MAVLink identities
GSE_SYSTEM_ID = 1
GSE_COMPONENT_ID = 1

GROUND_SYSTEM_ID = 250
GROUND_COMPONENT_ID = 1

# Receive messages from the STM32
receiver = mavutil.mavlink_connection(
    f"udpin:{RELAY_IP}:{LOCAL_RX_PORT}",
    source_system=GROUND_SYSTEM_ID,
    source_component=GROUND_COMPONENT_ID,
    dialect="common",
    force_mavlink2=True,
)

# Send MAVLink messages to the UDP relay
sender = mavutil.mavlink_connection(
    f"udpout:{RELAY_IP}:{RELAY_TX_PORT}",
    source_system=GROUND_SYSTEM_ID,
    source_component=GROUND_COMPONENT_ID,
    dialect="common",
    force_mavlink2=True,
)

stop_event = threading.Event()
send_lock = threading.Lock()


def heartbeat_loop():
    """Transmit a MAVLink heartbeat every second."""

    while not stop_event.is_set():
        with send_lock:
            sender.mav.heartbeat_send(
                mavutil.mavlink.MAV_TYPE_GCS,
                mavutil.mavlink.MAV_AUTOPILOT_INVALID,
                0,
                0,
                mavutil.mavlink.MAV_STATE_ACTIVE,
            )

        stop_event.wait(1.0)


SERVO_MIN_US = 500
SERVO_NEUTRAL_US = 1500
SERVO_MAX_US = 2500
SERVO_COUNT = 4  # MAX_SERVOS in include/bsp.hpp

def set_servo(servo_num, pulse_us):
    """Command one GSE servo (1-SERVO_COUNT) and wait for acknowledgment."""

    if not 1 <= servo_num <= SERVO_COUNT:
        print(f"Servo number: 1-{SERVO_COUNT}")
        return

    if not SERVO_MIN_US <= pulse_us <= SERVO_MAX_US:
        print(
            f"Servo range: {SERVO_MIN_US}-{SERVO_MAX_US} us"
        )
        return

    command = mavutil.mavlink.MAV_CMD_DO_SET_SERVO

    # Discard stale acknowledgments.
    while receiver.recv_match(
        type="COMMAND_ACK",
        blocking=False,
    ) is not None:
        pass

    with send_lock:
        sender.mav.command_long_send(
            GSE_SYSTEM_ID,
            GSE_COMPONENT_ID,
            command,
            0,
            servo_num,
            pulse_us,
            0, 0, 0, 0, 0,
        )

    print(f"Servo {servo_num} command: {pulse_us} us")

    deadline = time.monotonic() + 2.0

    while time.monotonic() < deadline:
        ack = receiver.recv_match(
            type="COMMAND_ACK",
            blocking=True,
            timeout=0.2,
        )

        if ack is None:
            continue

        if (
            ack.command == command
            and ack.get_srcSystem() == GSE_SYSTEM_ID
            and ack.get_srcComponent() == GSE_COMPONENT_ID
        ):
            if ack.result == mavutil.mavlink.MAV_RESULT_ACCEPTED:
                print("ACK: ACCEPTED")
            else:
                print(f"ACK: REJECTED ({ack.result})")
            return

    print("ERROR: Command acknowledgment timeout")


def main():
    print("Waiting for STM32 heartbeat...")

    receiver.wait_heartbeat()

    print("Connected to GSE!")

    # Start transmitting ground station heartbeats.
    heartbeat_thread = threading.Thread(
        target=heartbeat_loop,
        daemon=True,
    )
    heartbeat_thread.start()

    try:
        while True:
            command = input("GSE> ").strip().lower()

            if command in ("exit", "quit"):
                break

            parts = command.split()

            if parts and parts[0] == "servo" and len(parts) in (2, 3):
                try:
                    # "servo <us>" keeps the old meaning: servo 1.
                    servo_num = int(parts[1]) if len(parts) == 3 else 1
                    pulse_us = int(parts[-1])
                    set_servo(servo_num, pulse_us)
                except ValueError:
                    print("Invalid servo number or pulse width")
            else:
                print(f"Commands: servo [1-{SERVO_COUNT}] <500-2500>, exit")

    except KeyboardInterrupt:
        print("\nStopping ground station")

    finally:
        stop_event.set()
        heartbeat_thread.join(timeout=2.0)

        sender.close()
        receiver.close()


if __name__ == "__main__":
    main()
