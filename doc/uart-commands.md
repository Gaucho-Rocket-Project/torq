# DAQ UART commands

The DAQ accepts these commands on **USART3 at 115200 baud, 8 data bits, no parity,
and 1 stop bit (8N1)**. Use a 3.3 V UART adapter and a shared ground.

| Adapter connection | DAQ pin |
| --- | --- |
| TX | PB11 (USART3 RX) |
| RX | PB10 (USART3 TX) |
| GND | GND |

The DAQ USB console carries diagnostic logs; send commands through the UART
adapter or the GSE shell described below.

The ground app also provides logging and eject buttons; see
[ground app DAQ controls](ground-daq-controls.md).

## GSE shell commands

With the GSE connected to the DAQ, enter these commands in the **GSE serial shell**:

| Shell command | UART command | Behavior |
| --- | --- | --- |
| `daq start` | `START_LOGGING` | Start acquisition, mounting the SD card if needed. |
| `daq stop` | `STOP_LOGGING` | Stop acquisition and leave the card mounted. |
| `daq eject` | `EJECT_SD` | Stop acquisition, flush logs, and unmount the card. |
| `daq status` | `STATUS` | Report heartbeat age and query DAQ state, SD mount status, log folder, and error codes. |

The GSE uses LPUART1 at 115200 baud, 8N1, separate from its USART3 shell console.
Connect the boards with 3.3 V UART signals:

| GSE connection | DAQ connection |
| --- | --- |
| PB6 (LPUART1 TX) | PB11 (USART3 RX) |
| PB7 (LPUART1 RX) | PB10 (USART3 TX) |
| GND | GND |

The GSE assigns request IDs automatically and prints requests and replies through
the logger. For example (the actual ID varies):

```text
uart:~$ daq eject
<inf> daq_link: DAQ TX: 42,REQUEST,NONE,EJECT_SD
<inf> daq_link: DAQ RX: 42,ACCEPTED,NONE
<inf> daq_link: DAQ RX: 42,COMPLETED,SUCCESS
```

Wait for the final reply before issuing the next command. Failures and rejections
are logged as warnings. While a request is pending, repeating the same command
resends its ID; a different control command is refused. `daq status` can run
independently while a control request is pending. After 30 seconds without a final
reply, the logger warns and keeps the request pending so it can be retried.
Retries send a blank newline first to recover from a partial UART frame.
After a final reply, entering a command creates a new request. The first valid
heartbeat is logged to confirm UART reception; subsequent heartbeats are silent.
Duplicate handling does not survive DAQ resets.

### Status queries

**Flash both the GSE and DAQ firmware when adding STATUS support.** Older DAQ
firmware drops the unknown command, so heartbeats may be active while the query
still times out. Flash each build to its matching board:

```bash
west flash -d build/daq
west flash -d build/gse
```

`daq status` prints the current heartbeat observation immediately, then prints
fresh DAQ information when its reply arrives. Example:

```text
uart:~$ daq status
<inf> daq_link: DAQ heartbeat: active (last received 90 ms ago)
<inf> daq_link: DAQ TX: 45,REQUEST,NONE,STATUS
<inf> daq_link: DAQ heartbeat: active (last received 100 ms ago)
<inf> daq_link: DAQ state: LOGGING (last FSM error: 0)
<inf> daq_link: DAQ SD: mounted (last write error: 0)
<inf> daq_link: DAQ SD log folder: /SD:/0123456789abcdef0123456789abcdef
```

Heartbeat is `active` if received within 3 seconds, `stale` after that, or
`not seen` before the first heartbeat. This indicates reception, not overall DAQ
health. State and SD values are a snapshot taken by the DAQ when it handles the
request. `mounted` describes filesystem state, not the physical card-detect
switch. The log folder is `none` when no session exists, including after eject.
The SD error is the last recorded write error; it is not a card-health test.

Status queries do not change the FSM, mount the card, or replace the last control
request's retry record. Repeating a status query reads current values again.
The GSE reports a timeout after 5 seconds with no status reply, marking remote
values unknown. An active heartbeat does not prove the GSE-to-DAQ direction works.
A query can also be delayed while the DAQ is busy with synchronous storage work.

### Troubleshooting the GSE connection

`DAQ TX` confirms that the GSE transmitted a request; wait for `DAQ RX` to confirm
a reply. `DAQ heartbeat received; UART RX verified` confirms reception from the
DAQ but does not test the opposite direction.

RX loss warnings report hardware `overrun`, `parity`, `framing`, `noise`, and
`break` flags separately from software `buffer_overflow`. Warnings aggregate
the flags observed since the previous warning and print at most once per second.
Framing/noise errors warrant checking crossed TX/RX wiring, common ground, baud
rate, and whether another adapter is driving the same signal. An overrun means
the UART hardware was not serviced quickly enough; buffer overflow means the
software receive queue filled. Neither warning alone identifies a wiring fault.
PB7 has an internal pull-up to hold RX idle while the DAQ is disconnected.

## Command table

Send case-sensitive ASCII frames in the form
`<request_id>,REQUEST,NONE,<command>`, terminated by LF (`\n`) or CRLF (`\r\n`).
In the examples below, `\n` represents an actual newline.

| Command | Example request | Allowed states | Successful result |
| --- | --- | --- | --- |
| `START_LOGGING` | `42,REQUEST,NONE,START_LOGGING\n` | `IDLE`, `EJECTED` | Mounts the card if needed and starts sensor acquisition. Enters `LOGGING`. A remount after ejection creates a new log session. |
| `STOP_LOGGING` | `43,REQUEST,NONE,STOP_LOGGING\n` | `LOGGING` | Waits for acquisition workers to stop and enters `IDLE`. The card stays mounted; this command does not confirm that buffered records have reached the card. |
| `EJECT_SD` | `44,REQUEST,NONE,EJECT_SD\n` | `IDLE`, `LOGGING`, `EJECTED` | Stops acquisition, drains and syncs queued records, closes log files, and unmounts the card. Enters `EJECTED`. |
| `STATUS` | `45,REQUEST,NONE,STATUS\n` | All states while the UART handler runs, including `ERROR` | Returns a status snapshot without changing state. |

**Remove the SD card only after receiving `COMPLETED,SUCCESS` for `EJECT_SD`.**
`ACCEPTED` alone does not confirm ejection. No separate stop command is required
before ejecting. After reinserting a card, use a new `START_LOGGING` request to
mount it and resume recording.

These are all currently supported commands. `RTC GET` and `RTC SET` have been removed.

## Replies

Control replies use `<request_id>,<type>,<result>` and end in LF. The ID matches the request.

| Example reply | Meaning |
| --- | --- |
| `44,ACCEPTED,NONE` | The FSM event was queued; the operation is not yet complete. |
| `44,COMPLETED,SUCCESS` | The requested operation finished successfully. For eject, the card is unmounted. |
| `44,FAILED,INTERNAL_ERROR` | Event queuing or operation execution failed. Ejection is not confirmed by this reply. |
| `44,REJECTED,INVALID_STATE` | The current FSM state does not allow the command, another operation is pending, or the FSM has an error. |
| `44,REJECTED,INVALID_REQUEST` | A decoded request omitted its command, or reused the latest accepted ID with a different command. |

A status request returns one frame, without `ACCEPTED` or `COMPLETED`:

```text
45,STATUS,LOGGING,MOUNTED,/SD:/0123456789abcdef0123456789abcdef,0,0
```

Fields are `<request_id>,STATUS,<state>,<sd>,<folder>,<fsm_error>,<sd_write_error>`.
State is `IDLE`, `LOGGING`, `STOPPING`, `ERROR`, or `EJECTED`. SD is `MOUNTED` or
`UNMOUNTED`; folder is `/SD:/` plus the 32-character lowercase hex session ID, or
`NONE`. Both error fields are signed 32-bit integers. Frames end in LF.

The DAQ also sends `heartbeat` followed by CRLF once per second after successful
startup. It is telemetry, not a command or acknowledgment.
It also sends a 1 Hz `SENS1` sensor frame; see [sensor telemetry](sensor-telemetry.md).

## Request IDs and retries

- Use an unsigned 32-bit request ID (`0` through `4294967295`), with a new ID for each operation.
- Send one control request at a time and wait for a completion, failure, or rejection reply.
  A status query may run alongside it using a different request ID.
- To retry the latest accepted request, resend the same ID and command. The DAQ
  replays its latest status without executing that operation again.
- Only the latest accepted request is remembered, in RAM. Duplicate suppression
  does not cover older requests or resets; do not replay older operations after
  submitting a new one.
- Command/status frames must be shorter than 128 bytes, including the terminator. Malformed,
  unknown-command, or oversized frames are discarded and logged on USB without
  a protocol reply. Non-request messages are ignored.
- After receive loss or a timeout, send a blank LF to resynchronize, then retry
  the current request.

## Direct UART adapter examples

With file descriptor 3 already opened on the UART adapter, send each command
when ready and wait for its reply before sending the next:

```bash
printf '42,REQUEST,NONE,START_LOGGING\n' >&3
printf '43,REQUEST,NONE,STOP_LOGGING\n' >&3
printf '44,REQUEST,NONE,EJECT_SD\n' >&3
printf '45,REQUEST,NONE,STATUS\n' >&3
```

The command definitions live in
[demo_protocol.hpp](../shared/protocols/include/demo_protocol.hpp), and request
handling lives in [fsm_uart.cpp](../apps/daq/src/app/fsm_uart.cpp).
