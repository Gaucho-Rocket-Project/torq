# Ground controller (laptop software)

A desktop app for the torq GSE board, over MAVLink 2 on UDP. It covers what the
**torq/main firmware** defines, for **four servos**:
- board and laptop heartbeats;
- `MAV_CMD_DO_SET_SERVO` (servo number, pulse in µs), with the board's
  `COMMAND_ACK` per command.

It needs no firmware changes. torq/main currently has `MAX_SERVOS 1`, so the
board answers **DENIED** for servos 2–4. The window shows that on those rows,
and they work without app changes once the firmware gets more servos.

## Run

```bash
cd software
python -m pip install -r requirements.txt
python src/ground_controller.py                  # real board
python src/ground_controller.py --sim            # simulated torq/main board (1 servo)
python src/ground_controller.py --sim --sim-servos 4 --sim-loss 0.3
python -m unittest discover -s tests -v
```

**Simulator options:**
- **`--sim`:** starts a simulated torq/main board on localhost, over real UDP,
  and connects to it.
- **`--sim-servos`:** how many servos the simulated board has. The default, 1,
  matches torq/main; use 4 for the planned board.
- **`--sim-loss`:** drops that fraction of packets in each direction, to show
  the retries.

## Network setup (direct mode)

torq/main has fixed addresses (`prj.conf`, `ethernet_transport.hpp`):

| | IP | UDP port |
|---|---|---|
| Board | 192.168.10.2 | listens on 14551 |
| Laptop | **192.168.10.1** | listens on 14550 |

1. **Static IP:** give the Ethernet adapter connected to the board a static IP
   of **192.168.10.1**, netmask 255.255.255.0.
   - **Why:** the board only accepts packets from that address.
   - **Otherwise:** the app says so when you press Connect, because it can't
     listen on an address the computer doesn't have.
2. **Firewall (Windows):** allow inbound UDP 14550 for Python. Accept the
   prompt the first time.
   - **If you miss it:** with no board heartbeat after 3 s, the log lists what
     to check.
3. **Mac:** if you use Jacob's `tools/udp_relay.py`, pick the
   **"Via udp_relay.py"** mode. The app then talks to the relay on localhost
   (receives on 14600, sends to 14601).

All addresses and ports can be edited in the window and are remembered.

## The window

**Connection row:**
- **Mode:** Direct or relay, or Simulation with `--sim`.
- **Addresses:** laptop and board IP and port.
- **Retry interval:** default 500 ms.
- **Connect**, plus the connection status.

**Servos (left column), one row per servo:**
- **Name box:** placeholder "Servo 1–4", remembered between runs.
- **Slider and µs box:** range **1000–2000 µs**. torq/main itself accepts
  500–2500.
- **Presets** 1000 / 1500 / 2000, and **Send**.
- **Only Send sends.** The presets, the slider and the µs box just set the value;
  nothing goes to the board until you press **Send**. The window says so above
  the servos, and a row whose box holds an unsent value shows
  "N µs set, not sent - press Send".
- **Status line:** the last **commanded** value and its result (ACCEPTED in
  N ms / DENIED / FAILED / waiting for ACK (send N)).
  - **Commanded, not measured:** the board reports no servo position.

**Link (right column):**
- **Board heartbeat:** connected, or **LOST** after 3 s with no heartbeat.
- **Laptop heartbeat:** the app sends one as system 250 once a second. The
  board only counts the laptop as connected while these arrive (its yellow LED).
- **Counters:** commands, packets, retries, ACKs and average round-trip time.
- **Link log:** in the window only. Nothing is saved to a file, and the board
  doesn't record servo commands either.

## Retries and ACKs

- **One current command per servo:** pressing Send again on that servo
  replaces the current command **at once**, and the old command's retries stop.
- **Retried until acknowledged:** each servo's current command is resent every
  retry interval, with MAVLink's `confirmation` counting up, until an ACK is
  matched to it.
  - **In parallel:** several servos can retry at the same time.
  - **No limit:** retries stop only on an ACK, a new input, or Disconnect.
- **Any ACK result ends the retries:**
  - **ACCEPTED:** the command took.
  - **DENIED:** the board has no such servo (torq/main's `MAX_SERVOS`).
  - **FAILED:** the board couldn't set the PWM.
- **No servo in the ACK:** the board's `COMMAND_ACK` doesn't say which servo it
  answers. So ACKs are matched to sends **oldest first**, because the board
  answers in the order packets arrive.
  - **Presumed lost:** a send with no ACK within 60% of the retry interval
    (300 ms by default; a direct-cable ACK takes milliseconds).
  - **Stale ACK:** an ACK for a command that was already replaced changes
    nothing.
- **Limitation:** if commands for *different* servos are in flight at the same
  moment **and** a packet is lost, an ACK can be credited to the wrong servo.
  Normal one-servo-at-a-time use isn't affected. A firmware ACK that echoed
  the servo number (e.g. in `result_param2`) would remove the ambiguity.

## Files

| File | What |
|---|---|
| `src/ground_controller.py` | The window (PySide6) and the command-line options |
| `src/servo_commands.py` | Per-servo commands, retries, ACK matching. No Qt, no sockets |
| `src/torq_link.py` | MAVLink 2 over UDP (pymavlink): heartbeat, `DO_SET_SERVO`, receive |
| `src/sim_board.py` | Simulated torq/main board, the same rules as `mavlink_service.cpp` |
| `tests/` | Logic tests with a fake clock; link and simulator over real localhost UDP; offscreen window tests |
