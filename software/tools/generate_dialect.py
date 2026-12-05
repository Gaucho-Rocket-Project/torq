#!/usr/bin/env python3
"""Generate src/gse_mavlink.py, the app's MAVLink dialect, from protocols/gse.xml.

    python tools/generate_dialect.py                    # uses ../protocols/gse.xml
    python tools/generate_dialect.py --xml path/to/gse.xml

gse.xml includes common.xml (which includes standard.xml and minimal.xml).
Those come from the installed pymavlink, so the repo's external/mavlink-spec
submodule does not need to be checked out. The output is one Python module
holding every common message plus torq's own (GSE_STATUS, DAQ_SENSORS,
DAQ_CONTROL, DAQ_CONTROL_ACK, GSE_RELAY_CONTROL, GSE_RELAY_STATUS,
DAQ_LOAD_CELL). Run this again whenever gse.xml changes;
tests/test_dialect.py fails while the module is out of date.
"""
from __future__ import annotations

import argparse
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SOFTWARE = os.path.dirname(HERE)
DEFAULT_XML = os.path.join(SOFTWARE, "..", "protocols", "gse.xml")
OUTPUT = os.path.join(SOFTWARE, "src", "gse_mavlink.py")
INCLUDED = ("common.xml", "standard.xml", "minimal.xml")


def generate(xml: str, output: str) -> None:
    import pymavlink
    from pymavlink.generator import mavgen

    bundled = os.path.join(os.path.dirname(pymavlink.__file__), "dialects", "v20")
    with tempfile.TemporaryDirectory(prefix="gse-dialect-") as tmp:
        for name in INCLUDED:
            shutil.copy(os.path.join(bundled, name), tmp)
        shutil.copy(xml, os.path.join(tmp, "gse.xml"))
        opts = mavgen.Opts(output, wire_protocol="2.0", language="Python3", validate=True)
        if not mavgen.mavgen(opts, [os.path.join(tmp, "gse.xml")]):
            raise SystemExit("mavgen failed")
    with open(output, "rb") as f:             # same line endings as the rest of the repo
        data = f.read().replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
    with open(output, "wb") as f:
        f.write(data)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--xml", default=DEFAULT_XML, help="gse.xml to generate from")
    parser.add_argument("--output", default=OUTPUT, help="module to write")
    args = parser.parse_args()
    if not os.path.isfile(args.xml):
        print(f"not found: {args.xml}", file=sys.stderr)
        return 1
    generate(os.path.abspath(args.xml), os.path.abspath(args.output))
    print(f"wrote {os.path.normpath(args.output)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
