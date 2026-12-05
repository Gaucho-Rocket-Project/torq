# DAQ load cell: LC103B and ADS1256

This adds the load cell to the STM32L496 DAQ's SD acquisition and 1 Hz live stream through GSE Ethernet/MAVLink to the ground app. The ADS1256 is configured for **AIN2 minus AIN3**, matching page 3 of the supplied `LCD & Load Cell HSI.pdf`. The ADC's AIN0/AIN1 analog-accelerometer input and the document's LCD example are not part of this implementation. The existing sensor frame is preserved, with a separate load-cell frame alongside it.

## Wiring

| ADC module signal | DAQ connection |
| --- | --- |
| SCLK | PB13 / SPI2 SCK |
| DIN | PB15 / SPI2 MOSI |
| DOUT | PB14 / SPI2 MISO |
| CS | PC5 / expansion GPIO 1 |
| DRDY | Not connected; readiness is read from SPI STATUS bit 0 |
| GND | DAQ common ground |
| PDWN / SYNC | Hold high at the module's digital supply (normally 3.3 V); firmware uses software RESET |
| AIN2 | Force+ from the existing conditioned load-cell circuit |
| AIN3 | Force− from the existing conditioned load-cell circuit |

PC5 is active-low CS. PB0 is no longer used by the ADC driver. PC5 is configured inactive before any sensor transactions, including when load-cell acquisition is disabled. An external CS pull-up holds the ADC deselected during MCU reset. The CS assignment replaces its previous generic expansion use.

The user reports **5 V load-cell excitation**. Keep excitation power distinct from SPI logic. Verify the module's actual digital supply and DOUT/DRDY levels before connecting: the ADS1256 IC has a separate digital supply, and the module's power input is not a statement of its logic-output voltage. PDWN must not float or be held low. Input voltage/common-mode limits still apply to each analog pin; a differential measurement does not permit arbitrary voltages relative to ADC ground.

## Shared SPI2 bus

The ADS1256 runs in mode 1 at a requested 500 kHz. MAX31856 and ADXL345 retain mode 3. All transfers use the existing `spi_decoder` mutex. The decoder parks at Y15 before mode changes; external CS stays inactive during mode setup, then remains asserted across the ADC command, required read delay, and data bytes. Cleanup deasserts CS before releasing the SPI controller, including on transfer failures. No conversion-ready wait holds the bus lock.

**ADXL345 hardware caveat:** Analog Devices warns that other SPI traffic can look like I²C when ADXL345 CS is high. Its recommended shared-bus circuit ORs CS with SDI so the accelerometer sees SDA high while deselected (datasheet Figure 36). Mode switching and software mutual exclusion do not replace that hardware protection. Verify this on the actual shared bus, particularly when enabling the ADXL345. This change preserves the current firmware's existing ADXL345 initialization setting.

## Enable and read

1. Copy [`apps/daq/loadcell.ini`](../apps/daq/loadcell.ini) to the root of the SD card as `loadcell.ini`. Keep the existing thermocouple `config.ini`.
2. Wire CS to PC5; leave DRDY disconnected, with Force+ on AIN2 and Force− on AIN3.
3. Build/flash both DAQ and GSE, restart the rebuilt ground app, and reboot the DAQ. Expect `ADS1256 ready: AIN2-AIN3, gain 1, 100 SPS, CS PC5, ready via SPI STATUS`.
4. The ground app DAQ tab shows the load-cell row at 1 Hz whenever the DAQ is ready, including while SD logging is stopped or the card is ejected. USB diagnostics also print raw counts and ADC input µV.
5. Start logging with the existing DAQ commands. `load_cell` rows are added to the session's sensor CSV. Stop/eject waits for the load-cell worker before SD flush/unmount.

Missing `loadcell.ini` or `enabled=false` disables acquisition. Invalid settings or failed enabled-device initialization produce an explicit startup error; they do not silently claim a working sensor. The driver checks register readback and self-calibrates the ADC. Startup includes a 100 ms quiet interval before first access and after SELFCAL, allowing calibration to finish before polling STATUS at the configured 100 SPS / 7.68 MHz clock. This self-calibration does **not** tare the load cell.

The converter runs at 100 SPS with a 7.68 MHz oscillator. The recording worker polls the STATUS register over SPI every millisecond, records fresh conversions, and reports prolonged missing data as timeout rows. It does not manufacture duplicate rows when STATUS reports busy. Scheduling/bus contention may lose conversions; this is not a guarantee of lossless hard-real-time capture. USB diagnostics use cached samples while recording and read a latest conversion at 1 Hz while stopped.

The supplied config starts with gain 1, buffer off, and the module listing's 2.5 V reference. These are conservative bring-up settings for the existing conditioning circuit. After verifying the input swing/common-mode and conditioning gain, select 1, 2, 4, 8, 16, 32, or 64 as appropriate. Recalibrate after changing gain, reference, excitation, or analog circuitry. `reference_uv` must reflect the actual reference for accurate voltage conversion.

## Calibration and CSV

The load-cell capacity and actual conditioning transfer function have not been provided, so force is left **uncalibrated**, rather than assuming a capacity from the LC103B family datasheet. Calibrate the complete wired system using a known load:

- `zero_raw`: averaged raw count at the chosen zero-load condition.
- `calibration_counts`: averaged raw count with a known positive force **minus** `zero_raw`. This may be negative if polarity is reversed.
- `calibration_force_mn`: that known positive force in millinewtons. For a known mass in kg under standard gravity, use `mass_kg × 9806.65` mN, rounded to an integer.

Firmware computes `force_mn = (raw - zero_raw) * calibration_force_mn / calibration_counts` with 64-bit intermediate arithmetic. Leaving both calibration fields zero disables force conversion. ADC rail codes and force-overflow results never produce a valid force value. There is no automatic zero on boot.

Five columns are appended to the existing CSV (42 columns total):

| Column | Meaning |
| --- | --- |
| `load_raw` | Signed 24-bit converter count |
| `load_uv` | Differential ADC input voltage in µV, before software tare; not a reconstructed bridge voltage if external conditioning changes it |
| `load_force_mn` | Calibrated force in mN; blank when uncalibrated, saturated, or invalid |
| `load_flags` | Bit 0: raw sample received; bit 1: force calibrated/valid; bit 2: ADC rail saturation |
| `load_error` | 0 or negative errno; prolonged busy STATUS reports `-ETIMEDOUT` |

Other sensor rows leave these columns blank. Failed reads leave raw/voltage/force cells blank. A transport-valid ADC result alone does not prove that the physical load cell is connected or correctly wired.

## UART, MAVLink and app

DAQ sends a separate `LOAD1,` line each second alongside heartbeat and `SENS1,`. It contains 29 little-endian payload bytes plus CRC-16/CCITT-FALSE, encoded as hex, followed by newline (69 bytes total). Each line fits its own existing UART queue entry; the GSE receive ring can hold the complete heartbeat and both sensor frames.

Fields are `sequence`, `time_boot_ms`, `sample_time_ms` (uint32), `raw`, `input_uv`, `force_mn`, `error` (int32), and `flags` (uint8). Sequence matches the corresponding sensor snapshot. Flags use the CSV validity bits plus bit 3 for enabled. Disabled channels are still reported. Samples older than 3 seconds lose their validity and report timeout. Malformed frames, CRC failures and inconsistent flags are rejected without affecting pending commands.

GSE forwards the sample as custom MAVLink 2 `DAQ_LOAD_CELL` (42006) using the same field meanings. The app displays force in N only when calibrated/valid, differential input in mV, raw counts, health and sample age. It clears readings when load-cell packets stop for more than 3 seconds, even if other sensor packets and GSE heartbeats continue. This is compatible with existing `DAQ_SENSORS`; an older DAQ without `LOAD1` leaves the new row unavailable.

## Validation and sources

The STM32L496 DAQ and STM32H753 GSE targets build. Host tests cover register sequencing/read delays, readback faults, CS cleanup and shared mode transitions, sign extension, calibration/overflow, strict config parsing, CSV alignment, and acquisition start/stop including a stuck-busy STATUS bit and invalid chip identification. Protocol tests cover UART CRC/validation and MAVLink forwarding; Qt tests cover packet reception, independent freshness and calibrated/uncalibrated/saturated/disabled/error display states. Actual module voltage levels, input scaling, sample timing, and mixed-device bus operation still require hardware verification. No hardware was flashed or actuated during development.

- [Omega LC103B family datasheet](https://assets.dwyeromega.com/spec/DS-LC103B.pdf)
- [Linked Teyleten Robot ADS1256 module](https://www.amazon.com/dp/B0F4DPM9J1)
- [TI ADS1256 datasheet](https://www.ti.com/lit/ds/symlink/ads1256.pdf)
- [Analog Devices ADXL345 datasheet, shared-bus guidance and Figure 36](https://www.analog.com/media/en/technical-documentation/data-sheets/adxl345.pdf)
