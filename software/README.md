# Ground controller (laptop software)

A desktop app for the torq GSE board, over MAVLink 2 on UDP. It covers the GSE
firmware on torq's **`daq_connection`** branch:
- **Heartbeats:** board and laptop.
- **Four servos:** `MAV_CMD_DO_SET_SERVO` + `COMMAND_ACK`, 500–2500 µs, one
  command in flight at a time.
- **IGN:** the board's timed relay (`GSE_RELAY_CONTROL` / `GSE_RELAY_STATUS`),
  with ARM, confirmation and **Turn off now**.
- **DAQ SD logging:** Start / Stop / Eject SD through the board
  (`DAQ_CONTROL` / `DAQ_CONTROL_ACK`). Retry is manual only.
- **DAQ readings:** `DAQ_SENSORS` and `DAQ_LOAD_CELL` once a second, shown in a
  table and charts and saved to a CSV.

Everything goes through the ground board over Ethernet; the app has no direct
serial connection to the DAQ.

## Run

```bash
cd software
python -m pip install -r requirements.txt
python src/ground_controller.py                  # real board
python src/ground_controller.py --sim            # simulated board and DAQ
python src/ground_controller.py --sim --sim-loss 0.3 --sim-no-daq
python -m unittest discover -s tests -v
```

**Simulator options:**
- **`--sim`:** starts a simulated GSE board on localhost, over real UDP, with a
  simulated DAQ behind it, and connects to it. It follows the firmware's rules
  for servos, the relay, DAQ requests and readings.
- **`--sim-servos`:** how many servo outputs the simulated board has (default 4).
- **`--sim-loss`:** drops that fraction of packets in each direction, to show
  retries and unknown outcomes.
- **`--sim-no-daq`:** no DAQ behind the board. No readings arrive, and DAQ
  requests time out after 30 s.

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

The firmware has fixed addresses (`prj.conf`, `ethernet_transport.hpp`):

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

Three columns: **controls** (servos, IGN, DAQ logging) | **DAQ sensors** |
**link and log**.

**Connection row:** mode (direct / relay, or Simulation with `--sim`), laptop
and board IP and port, the servo retry interval (default 500 ms), **Connect**
and the connection status.

**Servos, one row per servo:**
- **Name box:** placeholder "Servo 1–4", remembered between runs.
- **Slider and µs box:** **500–2500 µs**, the range the firmware accepts.
- **Presets** 1000 / 1500 / 2000, and **Send**.
- **Only Send sends.** The presets, the slider and the µs box just set the
  value. A row whose box holds an unsent value shows
  "N µs set, not sent - press Send".
- **Status line:** the last **commanded** value and its result: ACCEPTED in
  N ms / DENIED / FAILED / waiting for ACK (send N) / queued. The board
  reports no servo position.

**IGN (the board's timed relay, PG12 / D7 / CN10 pin 2):**
- **Relay output:** OFF, ON with the time left, FAULT, or **UNKNOWN** with no
  status in the last 3 s. Unknown is never assumed to be OFF.
- **On for:** 1–60000 ms (default 1000), remembered.
- **ARM, then IGN:** IGN asks to confirm and shows the duration.
  - **Needs:** ARM, a fresh board heartbeat, and a fresh status that says OFF.
    The line under the buttons says what's missing.
  - **One IGN per ARM:** ARM clears after one IGN. **Esc**, a cancelled
    confirmation, a lost board heartbeat or Disconnect also disarm.
- **Turn off now:** OFF at once, whenever the link is open, armed or not.
- **Closing the window** sends OFF first.
- **Never resent:** if an ON gets no reply within 2 s, the window says the
  outcome is unknown; check the relay state before trying again.
- **What the board does:** it turns the relay off itself when the time is up,
  even with no network. The status shows the commanded GPIO, not the relay
  contacts.

**DAQ SD logging:**
- **Start logging**, **Stop logging**, **Eject SD** (asks first) and **Retry**.
- **Needs a fresh board heartbeat.** One request at a time: the buttons stay
  disabled until the request is finished.
- **Status line:** QUEUED (the board sent it to the DAQ) → ACCEPTED →
  COMPLETED / FAILED / REJECTED with the reason.
- **Nothing is resent automatically.** If a request gets no answer, press
  **Retry**: it sends the same request id, so the DAQ never carries it out
  twice, and a lost final reply is replayed.
- **TIMEOUT:** after 30 s without a final reply from the DAQ the board reports
  TIMEOUT. The outcome is unknown and the request stays pending; Retry.
- **Disconnecting while waiting** leaves the outcome unknown.
- **DAQ state:** whether the DAQ is logging (the `logging` flag in its
  readings), and what the last COMPLETED confirmed. Pull the SD card only
  after Eject SD shows COMPLETED.

**DAQ sensors:**
- **Table:** P0–P3, TC1–TC4, accelerometer and load cell: the value now, a
  detail column and a status. Invalid or disabled values show `-`, never 0.
  - **Pressure:** in mA until a range is set (see below), then in psi. Status
    BELOW 4 mA (no sensor / open loop), ABOVE 20 mA, NEAR MAX (90 % of the
    range).
  - **Thermocouples:** °C or °F, with the cold junction; MAX31856 faults by
    name, e.g. `FAULT 0x01: open circuit`.
  - **Load cell:** force in N if calibrated on the DAQ, otherwise the input in
    mV; disabled, saturated or errors are flagged.
- **Charts:** pressure, temperature and load cell over the last 2 minutes.
- **Stale:** after 3 s without a reading the values clear and the panel says
  STALE.
- **Channels & ranges...** (gse-simple style, remembered):
  - **Pressure:** a name per channel, plus the psi at 4 mA and at 20 mA.
    Leave both empty until the transducer's range is known; nobody has set
    them yet. psi = min + (µA − 4000) × (max − min) / 16000, as in
    `apps/daq/README.md`.
  - **Also:** thermocouple names, a load-cell name, °C / °F.
  - **Raw µA is always logged,** so a range change only affects psi from then on.
  - **Load-cell force** is calibrated on the DAQ (`loadcell.ini` on its SD
    card, see `doc/load-cell.md`), not in the app.

**Link column:**
- **Board heartbeat:** connected, or **LOST** after 3 s.
- **DAQ:** alive while its readings arrive, **LOST** after 3 s. The DAQ's own
  `heartbeat` line isn't forwarded by the board; its readings are.
- **Laptop heartbeat:** sent as system 250 once a second. The board only
  counts the laptop as connected while these arrive (its yellow LED).
- **Counters:** servo commands, packets, retries, ACKs and round-trip time.
- **Link log:** everything the app reports.
- **Save session log** (on by default, remembered): the session log and the
  sensor CSV. **Folder...** picks where; **Open** opens that folder.

## Session files

- **Where:** `Documents/GSE ground controller logs/` by default, or the folder
  picked with **Folder...**.
- **Session log** `session-YYYYMMDD-HHMMSS.log` (`-sim` in simulation): one
  line per entry, written to disk at once.

  ```text
  2026-12-05 15:29:19.042  LOG   Servo 1 -> 1500 µs
  2026-12-05 15:29:19.301  SENS  seq 812 P0 5.71 mA P1 11.99 mA P2 - mA ... logging 1
  2026-12-05 15:29:19.302  LOAD  seq 812 load raw 337119 100461 uV force 160.530 N ...
  ```

- **Sensor CSV** `sensors-YYYYMMDD-HHMMSS.csv`: one row per `DAQ_SENSORS` and
  per `DAQ_LOAD_CELL`, starting with the first reading.
  - **Columns:** raw µA and ADC counts, psi and the range in use (channels
    with a range), temperatures in °C, faults, acceleration and load cell.
    Blank = not valid.
  - **Not the full-rate data:** these are 1 Hz live snapshots. The DAQ's SD
    card has that.
- **New files** start each time the app starts or logging is turned back on.
- **If writing fails** (disk full, drive removed, folder not writable): file
  logging turns off and the link log says why.

## Servo retries and ACKs

- **One servo command in flight at a time:** the board's `COMMAND_ACK` doesn't
  say which servo it answers. So, as in Jacob's app, the window sends one servo
  packet and waits for its ACK before sending the next.
  - **Other servos wait their turn:** a command for another servo is queued
    and goes out as soon as the one in flight is answered or given up. A queued
    servo keeps only its latest value.
  - **Every ACK belongs to the packet in flight,** so it can't be credited to
    the wrong servo.
- **Send again on the servo in flight:** replaces its value. The old value is
  not resent; the new one goes out when the packet in flight is answered, or
  presumed lost after 60 % of the retry interval.
- **Retried until acknowledged:** the command in flight is resent every retry
  interval, with MAVLink's `confirmation` counting up.
  - **10 s limit:** 10 s worth of sends at the retry interval (20 at 500 ms,
    40 at 250 ms). One interval after the last one with no ACK it stops, and
    the row shows "NO ACK after 10 seconds - gave up"; the next queued servo
    then goes.
  - **Counted in sends:** if the timer runs late, the command still gets its
    full number of sends. Time spent queued doesn't count. If the interval is
    changed mid-command, the limit follows the new interval.
- **Any ACK result ends the retries:** ACCEPTED; DENIED (the board refuses
  that servo number or pulse); FAILED (the board couldn't set the PWM).

## MAVLink dialect

`src/gse_mavlink.py` is generated from `protocols/gse.xml` (plus pymavlink's
`common.xml`) by `tools/generate_dialect.py`. Don't edit it by hand: when
Jacob changes `gse.xml`, run

```bash
cd software
python tools/generate_dialect.py
```

`tests/test_dialect.py` checks the module against `protocols/gse.xml` and the
firmware's generated C headers (`generated/mavlink/gse/`). Until this branch
has `daq_connection`'s `gse.xml`, one of those checks is skipped with a note
saying so.

## Files

| File | What |
|---|---|
| `src/ground_controller.py` | The window (PySide6) and the command-line options |
| `src/servo_commands.py` | Servo commands: one in flight, queue, retries, ACK matching. No Qt, no sockets |
| `src/relay_control.py` | IGN: tokens, ARM, status freshness, no automatic resend. No Qt |
| `src/daq_control.py` | DAQ start / stop / eject over `DAQ_CONTROL`, manual retry, request ids. No Qt |
| `src/sensors.py` | DAQ readings: parsing, channel settings, status texts, chart history, CSV. No Qt |
| `src/sensor_panel.py` | The sensor table, charts and the channels & ranges dialog |
| `src/torq_link.py` | MAVLink 2 over UDP: heartbeat, servo, DAQ control, relay control, receive |
| `src/gse_mavlink.py` | Generated MAVLink dialect (see above) |
| `src/sim_board.py` | Simulated GSE board and DAQ, the firmware's rules |
| `src/session_log.py` | The session log file. No Qt |
| `tools/generate_dialect.py` | Regenerates `src/gse_mavlink.py` from `protocols/gse.xml` |
| `tests/` | Logic tests with a fake clock; link and simulator over real localhost UDP; offscreen window tests |
