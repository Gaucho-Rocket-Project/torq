## Teletraan
- - -

### Build

```bash
west build \
    -b nucleo_h753zi \
    ~/projects/grp/ground-station \
    -d ~/projects/grp/ground-station/build \
    -p always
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
