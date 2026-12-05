# Ground controller (laptop software)

A desktop app for the torq GSE board, over MAVLink 2 on UDP. It covers what the
**torq/main firmware** defines, for **four servos**:
- board and laptop heartbeats;
- `MAV_CMD_DO_SET_SERVO` (servo number, pulse in µs), with the board's
  `COMMAND_ACK` per command;
It also controls the **DAQ** over its command UART, from torq's
`daq_connection` branch: Start logging / Stop logging / Eject SD, and the DAQ
heartbeat. The ground board doesn't relay that yet, so the laptop connects to
the DAQ directly with a USB-to-UART adapter.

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
  and a simulated DAQ, and connects to both.
- **`--sim-servos`:** how many servos the simulated board has. The default, 1,
  matches torq/main; use 4 for the planned board.
- **`--sim-loss`:** drops that fraction of packets (and DAQ lines) in each
  direction, to show the retries.

## Windows executable

`dist/GSE-Ground-Controller.exe` is a single file with Python, Qt and the
libraries inside: copy it to any Windows 10/11 PC and double-click it. It
takes a few seconds to start (it unpacks itself first). Simulation:
`GSE-Ground-Controller.exe --sim`.

`dist/` is not committed (`.gitignore`); share the file another way, for
example as a GitHub release asset. To rebuild it after code changes:

```bash
cd software
python -m venv .venv
.venv/Scripts/python -m pip install pyinstaller -r requirements.txt
.venv/Scripts/python -m PyInstaller --noconfirm --onefile --windowed     --name GSE-Ground-Controller --paths src     --exclude-module tkinter --exclude-module numpy --exclude-module matplotlib     src/ground_controller.py
```

PyInstaller's `build/` folder and `.spec` file are ignored by git too. The
first run on a PC may get a Windows SmartScreen warning (the file isn't
signed): **More info -> Run anyway**. Windows Firewall asks once about UDP
14550; allow it, as for the Python version.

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

**DAQ (left column, under the servos):**
- **Port:** the USB-UART adapter's serial port (**Refresh** lists them again;
  you can also type one). **Connect DAQ** opens it at 115200 8N1. This is
  separate from the ground-board connection; either can be used alone.
- **Buttons:** **Start logging**, **Stop logging**, **Eject SD**.
  - **One request at a time:** the buttons are disabled until the DAQ gives a
    final answer.
  - **Resent until answered:** the same line is resent every retry interval.
    The DAQ replays its status for a repeated request id instead of running it
    again, so resending is safe; it also covers a lost `COMPLETED`.
  - **Stop waiting:** stops resending. The DAQ may still carry the request out.
  - **Eject SD asks first:** a confirmation dialog; Cancel sends nothing.
- **Status line:** waiting / `ACCEPTED`, then `COMPLETED`, `FAILED` or
  `REJECTED` with the reason.
- **DAQ state:** what the last `COMPLETED` confirmed (LOGGING, IDLE, SD
  EJECTED). The DAQ has no status query, so it is "unknown" until then.
- **Eject SD:** pull the card only after it shows `COMPLETED`.
- **DAQ terminal:** every line to and from the DAQ, timestamped: `app>` sent
  by the buttons (including resends), `you>` typed, `daq<` received.
  **Show heartbeats** hides or shows the 1 Hz `heartbeat` lines.
  - **Typing:** the box under it sends a line exactly as typed, plus LF (up
    to 127 characters, ASCII). An empty line resynchronizes the DAQ's receiver.
  - **Typed requests are on their own:** they skip the Eject confirmation and
    the buttons don't track them; while one runs, the DAQ rejects button
    requests with `INVALID_STATE`.

**Link (right column):**
- **Board heartbeat:** connected, or **LOST** after 3 s with no heartbeat.
- **DAQ heartbeat:** with the DAQ connected in the DAQ panel, connected, or
  **LOST** after 3 s without its `heartbeat` line. Otherwise **not available**:
  the DAQ sends its heartbeat on its own UART (USART), and the ground board doesn't forward it
  to the laptop. The line stays until firmware forwards it.
- **Laptop heartbeat:** the app sends one as system 250 once a second. The
  board only counts the laptop as connected while these arrive (its yellow LED).
- **Counters:** commands, packets, retries, ACKs and average round-trip time.
- **Link log:** everything the app reports (connections, servo commands and
  ACKs, DAQ requests and results). Also saved to the session log file.
- **Save session log** (on by default, remembered): one file per session, see
  below. **Folder...** picks where; **Open** opens that folder. The path of the
  current file is shown under the checkbox.

## Session log file

- **Where:** `Documents/GSE ground controller logs/` by default, or the folder
  picked with **Folder...**.
- **Name:** `session-YYYYMMDD-HHMMSS.log` (`-sim` added in simulation). A new
  file starts each time the app starts or logging is turned back on.
- **Content:** one line per entry, written to disk at once:

  ```text
  2026-12-04 15:29:19.042  LOG   Servo 1 -> 1500 µs
  2026-12-04 15:29:19.044  APP>  1796426959,REQUEST,NONE,START_LOGGING
  2026-12-04 15:29:19.089  DAQ<  1796426959,ACCEPTED,NONE
  2026-12-04 15:29:19.120  YOU>  (a line typed in the DAQ terminal)
  ```

  - `LOG`: every link log line. `APP>` / `YOU>` / `DAQ<`: every DAQ terminal
    line, heartbeats included even when hidden in the window.
  - Board heartbeats and MAVLink packets aren't written one by one; their
    effects (connected, lost, ACK results) are in the `LOG` lines.
- **If writing fails** (disk full, drive removed, folder not writable): file
  logging turns off and the link log says why.

## Retries and ACKs

- **One current command per servo:** pressing Send again on that servo
  replaces the current command **at once**, and the old command's retries stop.
- **Retried until acknowledged:** each servo's current command is resent every
  retry interval, with MAVLink's `confirmation` counting up, until an ACK is
  matched to it.
  - **In parallel:** several servos can retry at the same time.
  - **10 s limit:** a command gets 10 s worth of sends at the retry interval
    (20 at 500 ms, 40 at 250 ms, 100 at 100 ms). One interval after the last
    one with no ACK it stops, and its row shows "NO ACK after 10 seconds - gave
    up". Press Send to try again. Retries also stop on an ACK, a new input, or
    Disconnect.
    - **Counted in sends:** if the computer runs the timer late, the command
      still gets its full number of sends, even if that takes a bit over 10 s.
    - **Interval changed mid-command:** the limit follows the new interval.
  - **Late ACK:** an ACK that still arrives for the given-up command is
    recorded.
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

## DAQ commands (plain-text protocol)

**Wiring:** a 3.3 V USB-UART adapter to the DAQ's header **J4** (USART3):

| Adapter | DAQ J4 |
|---|---|
| TX | pin 2 (RX, PB11) |
| RX | pin 3 (TX, PB10) |
| GND | pin 1 |
| — | pin 4 (3.3 V): leave unconnected |

**Lines** (from torq `shared/protocols` and `apps/daq/README.md` on
`daq_connection`):

```text
laptop -> DAQ: 1764892345,REQUEST,NONE,START_LOGGING
DAQ -> laptop: 1764892345,ACCEPTED,NONE
DAQ -> laptop: 1764892345,COMPLETED,SUCCESS
DAQ -> laptop: heartbeat          (once a second)
```

- **Replies:** `COMPLETED,SUCCESS`; `FAILED,INTERNAL_ERROR`;
  `REJECTED,INVALID_STATE` (wrong state, or another request running);
  `REJECTED,INVALID_REQUEST`.
- **Allowed:** Start from IDLE or SD EJECTED; Stop from LOGGING; Eject from
  IDLE, LOGGING or SD EJECTED.
- **Request ids:** the DAQ remembers the latest accepted id, so ids must not
  repeat, even after the app restarts. The app counts up from the current
  Unix time and remembers the last id it used.
- **Checked against the firmware:** `tests/test_daq_protocol.py` runs the
  firmware's own encode/decode cases; `tests/test_daq_commands.py` runs the
  firmware's request-handling cases against the simulated DAQ.

## Files

| File | What |
|---|---|
| `src/ground_controller.py` | The window (PySide6) and the command-line options |
| `src/servo_commands.py` | Per-servo commands, retries, ACK matching. No Qt, no sockets |
| `src/torq_link.py` | MAVLink 2 over UDP (pymavlink): heartbeat, `DO_SET_SERVO`, receive |
| `src/gse_dialect.py` | torq's `GSE_STATUS` message, added to pymavlink's parser so it decodes cleanly if the board sends it (not shown in the window). Checked against the firmware's generated header by `tests/test_gse_status.py` |
| `src/daq_protocol.py` | The DAQ's plain-text protocol: encode/decode with the firmware's rules. No Qt, no I/O |
| `src/daq_commands.py` | DAQ requests: one at a time, resent until a final reply, request ids |
| `src/daq_link.py` | Serial port (pyserial) and line framing for the DAQ |
| `src/sim_daq.py` | Simulated DAQ command UART, the same rules as `fsm_uart.cpp` |
| `src/sim_board.py` | Simulated torq/main board, the same rules as `mavlink_service.cpp` |
| `src/session_log.py` | The session log file. No Qt |
| `tests/` | Logic tests with a fake clock; link and simulator over real localhost UDP; offscreen window tests |
