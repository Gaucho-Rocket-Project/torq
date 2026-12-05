# Four GSE servo outputs

The NUCLEO-H753ZI firmware exposes four independent servo PWM outputs. Servo 1
keeps its existing PD14 connection.

| Servo / MAVLink number | MCU pin | Board label | Header position | PWM channel |
| --- | --- | --- | --- | --- |
| 1 | PD14 | D10 | CN7 pin 16 | TIM4 CH3 |
| 2 | PD15 | D9 | CN7 pin 18 | TIM4 CH4 |
| 3 | PE9 | D6 | CN10 pin 4 | TIM1 CH1 |
| 4 | PE11 | D5 | CN10 pin 6 | TIM1 CH2 |

Header assignments are from ST's [UM2407 Nucleo-144 MB1364 manual, CN7 and CN10 pinout tables](https://www.st.com/resource/en/user_manual/um2407-stm32h7-nucleo144-board-stmicroelectronics.pdf).
The timer pin functions also match the local STM32H753 pinctrl definitions.

These outputs avoid the active Ethernet pins, LPUART1 DAQ link on PB6/PB7,
USART3 console on PD8/PD9, and status LEDs. SPI1 remains disabled because its
board-default chip select shares PD14. The existing TIM12 LED PWM is unchanged.

All four channels use a **20 ms period (50 Hz)** and accept **500–2500 µs** pulses.
TIM4 and TIM1 each use a prescaler of 239 with the current 240 MHz timer clocks,
giving 1 µs counter resolution. Channels on the same timer share the 50 Hz period
but have independent pulse widths. Outputs start inactive; the app's initial
1500 µs values are not sent automatically.

Connect each servo signal to its listed PWM pin and use a shared ground. These
are 3.3 V signal outputs; servo power comes from a suitable separate servo supply,
not from a GPIO pin.

## Ground app

The app now has three tabs:

- **Servos:** four independent sliders/spin boxes and Send buttons, with pin labels.
- **DAQ:** logging commands, operation status, sensor-stream status, and all sensor readings.
- **Event log:** connection and command messages.

The Ethernet connection controls remain visible above the tabs. Enable manual
servo commands, choose a pulse width, then send the desired channel. The app
serializes outstanding servo requests because the standard COMMAND_ACK identifies
the command type, not a servo channel. The result label identifies the requested
servo. The hardware outputs continue independently after their commands complete.

MAVLink uses `MAV_CMD_DO_SET_SERVO`, `param1` = servo number 1–4 and `param2` = integer
pulse width in microseconds. The firmware rejects invalid channel/pulse ranges,
fractional values, NaN, and infinity before converting them to integers.

The GSE shell also supports each channel:

```text
servo set 1 1500
servo set 2 1500
servo set 3 1500
servo set 4 1500
servo status
servo set 4 off
```

## Updating and verification

Flash the GSE and reopen the rebuilt ground app:

```bash
west flash -d /Users/jacob/projects/grp/ground-station/build/gse
open /Users/jacob/Downloads/grp-ground-station-starter/build/GRPGroundStation.app
```

The DAQ firmware and MAVLink dialect do not change for this update. Validation
includes a successful GSE build, generated device-tree inspection for all four
pin/channel assignments, invalid-request tests, UDP routing/ACK tests for all four
servo numbers, DAQ/sensor regression tests, and offscreen inspection of the tabs.
Physical PWM waveforms and servo motion still require bench verification.
