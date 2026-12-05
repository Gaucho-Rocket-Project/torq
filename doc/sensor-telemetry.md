# DAQ live sensor telemetry

After successful DAQ initialization, live sensor snapshots and the existing
heartbeat are sent to the GSE once per second. Telemetry continues in IDLE and
EJECTED; SD logging does not need to be active. No shell command enables it.

During logging, telemetry copies the acquisition workers' latest samples without
reading their sensors or removing records from the SD queue. Outside logging,
it reads the sensors at 1 Hz without writing sensor records to the SD card.
Start/stop and idle reads are serialized. Slow sensor IO can delay an update;
missed periods are skipped instead of sending a burst of old readings.

This is a live snapshot, not a one-second average or a replacement for the
high-rate SD recording. The accelerometer FIFO is drained at most once per
snapshot while idle, retaining its newest drained entry and overrun flag.

## Measurements

| Fields | Channels | Units / interpretation |
| --- | --- | --- |
| `temperature_mc`, `cold_junction_mc` | TC1–TC4 | Millidegrees Celsius; divide by 1000 for °C. |
| `tc_fault` | TC1–TC4 | MAX31856 fault register; only meaningful when its validity bit is set. |
| `pressure_ua`, `pressure_raw` | P0–P3, PC0–PC3 | Loop current in µA and raw ADC counts; divide current by 1000 for mA. No pressure calibration is applied. |
| `acceleration_mg`, `acceleration_raw` | X, Y, Z | Milli-g and raw ADXL345 counts; divide by 1000 for g. |
| `sequence` | Snapshot | Unsigned 32-bit counter, reset on DAQ reboot. Gaps can indicate dropped snapshots. |
| `time_boot_ms` | Snapshot | DAQ uptime when the snapshot is assembled, wrapping after about 49.7 days. |
| `temperature_time_ms`, `pressure_time_ms`, `acceleration_time_ms` | Sensor groups | Acquisition times in DAQ uptime, not GSE time or wall-clock UTC. |
| `logging` | DAQ | 1 while the acquisition workers are running, otherwise 0. |

`tc_enabled_mask`, `tc_valid_mask`, `cj_valid_mask`, `fault_valid_mask`, and
`pressure_valid_mask` use bits 0–3 for channel indices 0–3. Disabled and invalid
measurements must not be displayed as valid zeroes. Pressure validity means the
ADC read succeeded; it does not prove a transducer is connected or healthy.

`acceleration_flags` bit 0 marks valid XYZ data; bit 1 reports FIFO overrun for
that sample. FIFO overrun is expected to be possible during low-rate idle reads.
The DAQ clears validity for cached sensor groups older than 3 seconds.

## DAQ → GSE UART

The existing 115200 baud, 8N1 connection carries commands, replies, heartbeat,
and telemetry together:

- GSE PB6 TX → DAQ PB11 RX.
- GSE PB7 RX ← DAQ PB10 TX.
- Shared ground; 3.3 V UART levels.

Telemetry is a single 221-byte ASCII line: `SENS1,<hex>\n`. The hex contains a
105-byte explicitly serialized little-endian payload followed by a little-endian
CRC-16/CCITT-FALSE (polynomial 0x1021, initial value 0xffff). Field order is defined
in [sensor_protocol.cpp](../shared/protocols/src/sensor_protocol.cpp), independent
of C++ struct padding. The versioned prefix, exact length, CRC and flag masks are
validated before accepting the snapshot. A bad frame cannot replace good data.

A heartbeat and one sensor frame share a copied UART TX queue entry (232 bytes).
TX capacity is 256 bytes; control request/reply formats are unchanged. A full TX
queue drops that live snapshot and logs a warning rather than blocking sampling.

## GSE → ground app

The GSE consumes each new UART snapshot once and sends custom MAVLink 2 message
**DAQ_SENSORS (42001)** with **system ID 1, component ID 1**. It uses the existing
transport service, which prefers Ethernet. UDP is sent from GSE
`192.168.10.2:14551` to ground `192.168.10.1:14550`. A ground heartbeat is not
required before sensor transmission. No duplicate old snapshots are generated
when UART input stops; pending snapshots older than 3 seconds are discarded.

The schema is [gse.xml](../protocols/gse.xml). Regenerate C headers with:

```bash
/Users/jacob/zephyrproject/.venv/bin/python scripts/generate_mavlink.py
```

The Qt app at `/Users/jacob/Downloads/grp-ground-station-starter` includes the
matching generated GSE dialect and a live sensor table. Its bundled
`generated/mavlink` must be updated when the firmware dialect changes; the
upstream `common` dialect cannot decode message 42001. Sensor freshness is tracked
separately from GSE heartbeat freshness. After more than 3 seconds without a
snapshot (checked by the UI timer), numeric values clear and the table shows stale.

## Bring-up

Flash the corresponding build to each board:

```bash
west flash -d build/daq
west flash -d build/gse
```

Launch the rebuilt ground app, configure the host Ethernet interface as
`192.168.10.1/24`, and connect to `192.168.10.2:14551` with local port 14550.
Close any other listener using that port. Sensor values should arrive before
`daq start`; that command only starts the high-rate SD recording.

GSE logs `DAQ sensor stream received; forwarding via MAVLink` upon its first
valid sensor frame. `daq status` continues to query state, SD mount and folder.
Missing thermocouples and disabled accelerometers appear invalid/disabled instead
of generating fabricated readings.

## Validation

Host tests cover idle acquisition without SD writes, logging worker snapshots,
UART TX ownership with a full telemetry frame, CRC corruption/truncation,
coexistence with command replies, and field preservation through MAVLink decoding.
Both board firmwares build. The ground app includes a local UDP test:

```bash
ctest --test-dir /Users/jacob/Downloads/grp-ground-station-starter/build --output-on-failure
```

That test checks source IDs, corrupted MAVLink packets, sensor decoding, and
sensor timeout while GSE heartbeats continue. Physical sensor accuracy, sustained
hardware timing, and the complete two-board Ethernet path still require bench
verification.
