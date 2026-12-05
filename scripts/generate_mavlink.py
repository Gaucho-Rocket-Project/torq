#!/usr/bin/env python3

from pathlib import Path
from tempfile import TemporaryDirectory
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent

MAVLINK_DEFS = (
    ROOT
    / "external/mavlink-spec/message_definitions/v1.0"
)

CUSTOM_DIALECT = ROOT / "protocols/gse.xml"
OUTPUT = ROOT / "generated/mavlink"


def main():
    if not CUSTOM_DIALECT.is_file():
        raise FileNotFoundError(CUSTOM_DIALECT)

    if not MAVLINK_DEFS.is_dir():
        raise FileNotFoundError(
            "MAVLink submodule not initialized. "
            "Run: git submodule update --init --recursive"
        )

    with TemporaryDirectory(prefix="gse-mavlink-") as temp:
        temp_dir = Path(temp)

        # Copy upstream XML definitions into temporary storage.
        for xml_file in MAVLINK_DEFS.glob("*.xml"):
            shutil.copy2(
                xml_file,
                temp_dir / xml_file.name,
            )

        # Add our custom dialect without changing the submodule.
        shutil.copy2(
            CUSTOM_DIALECT,
            temp_dir / "gse.xml",
        )

        OUTPUT.mkdir(parents=True, exist_ok=True)

        command = [
            sys.executable,
            "-m",
            "pymavlink.tools.mavgen",
            "--lang=C",
            "--wire-protocol=2.0",
            f"--output={OUTPUT}",
            str(temp_dir / "gse.xml"),
        ]

        print("Generating MAVLink 2 C headers...")
        subprocess.run(command, check=True)

    # Upstream test generation leaves whitespace-only lines in custom tests.
    testsuite = OUTPUT / "gse" / "testsuite.h"
    testsuite.write_text("\n".join(line.rstrip() for line in testsuite.read_text().splitlines()) + "\n")
    print(f"MAVLink generated successfully: {OUTPUT}")


if __name__ == "__main__":
    main()
