"""torq's custom MAVLink message GSE_STATUS, added to pymavlink's common dialect.

protocols/gse.xml (torq) defines:

    GSE_STATUS (id 42000)  "Ground support equipment status telemetry."
        uint32_t time_boot_ms   ms since board boot
        float    pressure_psi   "Example pressure measurement."
        uint8_t  system_state   "GSE operating state."

torq/main defines it but does not send it yet. This module lets the app
decode it as soon as the board starts sending it.

The class below is mavgen's own output for that definition (pymavlink 2.4,
MAVLink 2), copied so the app does not need a 2 MB generated dialect. Its
crc_extra and length must match the firmware's generated header
(generated/mavlink/gse/mavlink_msg_gse_status.h: MAVLINK_MSG_ID_GSE_STATUS_CRC
and _LEN); tests/test_gse_status.py checks that. If gse.xml changes, regenerate
with pymavlink.tools.mavgen --lang=Python3 and copy the class again.
"""
from __future__ import annotations

import struct

from pymavlink.dialects.v20 import common as mavlink2

MAVLINK_MSG_ID_GSE_STATUS = 42000
GSE_STATUS_CRC_EXTRA = 19
GSE_STATUS_LEN = 9


class MAVLink_gse_status_message(mavlink2.MAVLink_message):
    """
    Ground support equipment status telemetry.
    """

    id = MAVLINK_MSG_ID_GSE_STATUS
    msgname = "GSE_STATUS"
    fieldnames = ["time_boot_ms", "pressure_psi", "system_state"]
    ordered_fieldnames = ["time_boot_ms", "pressure_psi", "system_state"]
    fieldtypes = ["uint32_t", "float", "uint8_t"]
    fielddisplays_by_name: dict = {}
    fieldenums_by_name: dict = {}
    fieldunits_by_name: dict = {"time_boot_ms": "ms"}
    native_format = bytearray(b"<IfB")
    orders = [0, 1, 2]
    lengths = [1, 1, 1]
    array_lengths = [0, 0, 0]
    crc_extra = GSE_STATUS_CRC_EXTRA
    unpacker = struct.Struct("<IfB")
    instance_field = None
    instance_offset = -1

    def __init__(self, time_boot_ms: int, pressure_psi: float, system_state: int):
        mavlink2.MAVLink_message.__init__(self, MAVLink_gse_status_message.id,
                                          MAVLink_gse_status_message.msgname)
        self._fieldnames = MAVLink_gse_status_message.fieldnames
        self._instance_field = MAVLink_gse_status_message.instance_field
        self._instance_offset = MAVLink_gse_status_message.instance_offset
        self.time_boot_ms = time_boot_ms
        self.pressure_psi = pressure_psi
        self.system_state = system_state

    def pack(self, mav, force_mavlink1: bool = False) -> bytes:
        return self._pack(mav, self.crc_extra,
                          self.unpacker.pack(self.time_boot_ms, self.pressure_psi, self.system_state),
                          force_mavlink1=force_mavlink1)


def register() -> None:
    """Teach pymavlink's MAVLink 2 parser the GSE_STATUS message (idempotent)."""
    mavlink2.mavlink_map[MAVLINK_MSG_ID_GSE_STATUS] = MAVLink_gse_status_message


def gse_status_encode(time_boot_ms: int, pressure_psi: float,
                      system_state: int) -> MAVLink_gse_status_message:
    return MAVLink_gse_status_message(time_boot_ms, pressure_psi, system_state)


register()
