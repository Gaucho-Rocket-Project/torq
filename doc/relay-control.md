# GSE timed relay

The NUCLEO-H753ZI drives the existing SRD-S-105DM-F-C1 relay circuit through **PG12**, exposed as **D7 / CN10 pin 2**. This pin does not overlap the four servo PWM outputs, DAQ UART, console, or Ethernet pins in the current board configuration.

## Wiring from the supplied ESP32 schematic

| Existing connection | STM32 connection |
| --- | --- |
| GPIO32 signal into R1 (1 kΩ), then Q1 base | PG12 / D7 / CN10 pin 2 |
| Controller GND | Nucleo GND, shared with Q1 emitter and buck converter ground |
| Relay coil supply | Existing external +5 V supply |

The existing Q1 low-side transistor circuit is **active-high**: PG12 high commands ON; low commands OFF. Firmware configures an inactive push-pull GPIO before starting networking. R2 (10 kΩ base-to-emitter pull-down) is still needed to hold Q1 off while the MCU pin is high impedance during reset/boot. Keep the coil flyback diode, with its cathode toward +5 V. Do not connect the coil or +5 V directly to PG12. The servo level shifter is separate from this relay control path.

The supplied schematic establishes the signal polarity, but it does not prove the driver is adequately sized. Sanyou's standard 5 V SRD coil draws about 71 mA. With a 3.3 V GPIO, R1 = 1 kΩ supplies only roughly 2–3 mA of base current; Q1 saturation at that coil current is not established by the 2N3904 datasheet's specified saturation tests. Verify coil voltage and transistor voltage under load before relying on the driver. The pictured relay contact common (11) also appears unconnected; the contact-side circuit needs to be completed for the intended load. Firmware cannot correct either wiring issue. The special suffix C1 is not characterized by the standard series sheet.

Sources: [ST UM2407 connector pinout](https://www.st.com/resource/en/user_manual/um2407-stm32h7-nucleo144-board-stmicroelectronics.pdf), [Sanyou SRD datasheet](https://sanyourelay.oss-cn-shenzhen.aliyuncs.com/upload/file/20231030/0eb9646804554dc48ea30994eb2424c4.pdf), [onsemi 2N3904 electrical characteristics](https://www.onsemi.com/pdf/datasheet/2n3903-d.pdf).

## App operation

In the **Servos** tab, use the **Timed relay — PG12 / D7 / CN10 pin 2** section:

1. Connect and wait for a fresh GSE heartbeat and relay output OFF report.
2. Set **On duration** (1–60,000 ms; default 1,000 ms).
3. Click **Turn on for duration**. GSE turns the GPIO on and starts a local one-shot timer.
4. **Turn off now** cancels the pulse early. It remains available while a reply is pending or the heartbeat is stale, provided the app's UDP connection is open.

Output reports arrive after commands and at 1 Hz. They report GPIO commands, not measured relay contacts. An ON report includes the remaining duration at the time of that report. A missing reply is shown as unknown, without automatic retry. A stale/disconnected output report is also unknown, never assumed OFF.

The timer expires in a Zephyr timer ISR and writes the STM32 GPIO directly; Ethernet processing, app closure, SD logging, and network loss do not control the off deadline. A second ON while active is rejected rather than extending the pulse. The configured interval is the GPIO pulse duration, subject to kernel timing/interrupt latency. Mechanical contact operation/release adds delay, so very short pulses may not close the contacts. Sanyou specifies up to 8 ms operation and 5 ms release without a diode; the fitted flyback diode affects release time.

## Protocol and implementation

Both firmware and app must use the updated GSE MAVLink dialect:

| Message | ID | Purpose |
| --- | --- | --- |
| `GSE_RELAY_CONTROL` | 42004 | GSE-issued token, duration in ms (0 = OFF), target system/component |
| `GSE_RELAY_STATUS` | 42005 | Next token, last request token/result, output state and remaining ms |

Only ground system/component 250/1 may issue relay commands addressed to GSE 1/1. ON consumes a GSE-issued token. Repeating the last successful ON with the same token and duration does not restart or extend it. Other stale ON tokens are rejected. OFF always attempts to make the output inactive, even with a stale token, and invalidates the token for any queued ON. Tokens are 32-bit, start randomly on GSE boot, and are not persistent or an authentication mechanism.

Implementation: `apps/gse/src/control/relay.cpp`, `apps/gse/include/control/relay_state.hpp`, `apps/gse/boards/nucleo_h753zi.overlay`, and `protocols/gse.xml`. No DAQ firmware update is needed for this feature.

## Validation

- GSE build for `nucleo_h753zi/stm32h753xx`.
- Host relay tests cover expiry, immediate OFF, duplicate/stale requests, overlapping ON requests, duration bounds, counter wrap, and GPIO failure reporting.
- Qt UDP tests cover routing/tokens, OFF override, stale status, lost replies, and no automatic retransmission. Existing servo, DAQ, sensor and tab UI tests also run.
- No relay or connected load was actuated during development. Hardware pulse timing and driver operation remain to be measured.
