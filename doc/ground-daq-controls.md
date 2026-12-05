# Ground app DAQ controls

The Qt ground app provides **Start logging**, **Stop logging**, **Eject SD**, and
**Retry pending command** in its DAQ SD logging panel. Connect to the GSE over
Ethernet first. The buttons are available when the GSE heartbeat is fresh;
missing DAQ replies are reported separately.

| Button | DAQ UART command | Successful result |
| --- | --- | --- |
| Start logging | `START_LOGGING` | Start recording; mount and create a session if needed. |
| Stop logging | `STOP_LOGGING` | Stop recording; leave the SD card mounted. |
| Eject SD | `EJECT_SD` | Stop recording, flush and close logs, unmount the SD card. |
| Retry pending command | Same command and request ID | Retry or recover the final reply without starting another operation. |

Live 1 Hz sensor telemetry continues when recording is stopped or the SD is
unmounted. The DAQ's FSM remains responsible for allowing/rejecting each operation.

## Progress and errors

The app distinguishes a request sent to the GSE, a UART request sent by the GSE,
DAQ acceptance, and final completion. The **SD ejected — safe to remove** message
is shown only after the DAQ replies `COMPLETED,SUCCESS` for that eject request.
Failures/rejections are displayed in the result label and event log. Stop alone
does not make the card ready for removal.

Only one control operation can be pending. The other three operation buttons are
disabled while it is pending; retry resends the same ID. The GSE refuses unrelated
shell control requests during a remote operation, and refuses remote operations
while a shell control request is pending. `daq status` and sensor telemetry can
continue alongside an operation.

After 30 seconds without a final response, the outcome is **unknown**. It stays
pending and can be retried. Retry is manual; the app does not continually send
commands or automatically resend after reconnecting. Disconnecting while pending
shows an unknown outcome. Control request/result caches are held in RAM and do
not survive app, GSE, or DAQ restarts.

## MAVLink protocol

The source of truth is [gse.xml](../protocols/gse.xml). Both endpoints must use the
updated custom dialect; common MAVLink headers do not decode these messages.

- `DAQ_CONTROL` (42002): `request_id`, `target_system`, `target_component`, `action`.
- `DAQ_CONTROL_ACK` (42003): the same identifying fields plus `stage`, `result`.
- Actions: 1=start, 2=stop, 3=eject.
- Stages: 0=queued to UART, 1=DAQ accepted, 2=completed, 3=failed, 4=rejected,
  5=timeout with unknown outcome.
- Results: 0=none, 1=success, 2=invalid request, 3=invalid state/busy,
  4=internal/UART error.

The ground app sends as system 250/component 1 to system 1/component 1. The GSE
checks source and target IDs, and returns replies targeted at the ground app.
The app checks reply source, target, request ID, action, and stage/result pairing.
The existing configured-peer IP/port checks remain in effect.

Ground request IDs and UART request IDs are separate. The GSE maps its pending
remote operation to the UART client's request ID. Progress/final UART replies
are forwarded from the MAVLink service thread. The most recent remote result is
cached so a retry after a lost UDP reply can recover it. A different action using
the same cached ID is rejected. This is latest-request duplicate handling, not a
persistent journal of older operations.

## Updating and validation

Flash the updated **GSE**, then quit and reopen the rebuilt ground app:

```bash
west flash -d /Users/jacob/projects/grp/ground-station/build/gse
open /Users/jacob/Downloads/grp-ground-station-starter/build/GRPGroundStation.app
```

The DAQ firmware from the preceding UART/sensor-streaming changes already supports
these operations and does not need another change for the buttons.

The host bridge test covers request ID mapping, pending-operation exclusion,
retry behavior, progress/final replies, rejection/failure, and UART unavailable.
The ground app UDP test covers all three operations, matching request IDs/targets,
invalid acknowledgments, timeout/retry, and disconnect behavior. The existing
sensor-stream UDP test still passes. These are host tests; the complete two-board
path and physical card removal still require bench verification.
