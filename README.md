## Teletraan
- - -

### Build
GSE:
```bash
west build -b nucleo_h753zi apps/gse -d build/gse
```
DAQ:
```bash
west build -b nucleo_l496zg apps/daq -d build/daq
```

Flash over ST-LINK (choose the matching board):
```bash
west flash -d build/daq
west flash -d build/gse
```

### Flash DAQ over USB DFU

Run these commands from the repository root. On macOS, install `dfu-util`
with Homebrew if needed:

```bash
brew install dfu-util
```

Build the DAQ firmware:

```bash
west build -b nucleo_l496zg apps/daq -d build/daq
```

Connect the DAQ's USB-C port with a data-capable cable. Enter the STM32 ROM
bootloader by holding the BOOT button down, then resetting or power-cycling the board.

Check that the bootloader is detected:

```bash
dfu-util -l
```

Look for device `0483:df11` and `alt=0` named `@Internal Flash` at
`0x08000000`. If it is absent, check the USB cable and boot mode before
continuing. Release the BOOT button without resetting, then flash:

```bash
dfu-util \
    -d 0483:df11 \
    -a 0 \
    -s 0x08000000:leave \
    -D build/daq/zephyr/zephyr.bin
```

If multiple STM32 DFU devices are connected, disconnect the others or add
`-S <serial>` using the DAQ's serial from `dfu-util -l`.

Redefine MAVLINK commands:
```bash
cp protocols/gse.xml \
    external/mavlink-spec/message_definitions/v1.0/gse.xml
python -m pymavlink.tools.mavgen \
    --lang=C \
    --wire-protocol=2.0 \
    --output=generated/mavlink \
    external/mavlink-spec/message_definitions/v1.0/gse.xml
```
