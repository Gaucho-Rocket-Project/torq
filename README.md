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

Flash:
```bash
west flash \
    -d ~/projects/grp/ground-station/build
```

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
