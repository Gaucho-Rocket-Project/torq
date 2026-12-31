# TORQ Shared Libraries

## Overview

The TORQ shared libraries provide hardware-independent binary serialization, packet processing, framing, and application-specific data representations.

Both libraries use C++20, support native host testing, and use caller-owned storage for serialization and framing operations.

## Library architecture

| Library | Responsibility |
|---|---|
| `torq_protocols` | Generic binary serialization, CRC, COBS, packets, framing, and stream parsing |
| `torq_messaging` | Application data models, payload codecs, semantic validation, and typed packets |

The messaging library depends on the protocol library. The protocol library does not depend on application-specific messaging definitions.

## Protocol components

| Header | Responsibility |
|---|---|
| `serialization.hpp` | Little-endian binary reading and writing |
| `crc.hpp` | CRC-16 checksum calculation and verification |
| `cobs.hpp` | COBS encoding and decoding |
| `packet.hpp` | Packet representation and serialization |
| `frame.hpp` | CRC-protected COBS frame processing |
| `parser.hpp` | Delimiter-based stream parsing |

## Messaging components

| Header | Responsibility |
|---|---|
| `messages.hpp` | Application message definitions |
| `sensors.hpp` | Sensor data definitions |
| `interface.hpp` | Semantic validation |
| `catalog.hpp` | Packet identifiers and interface version |
| `payload.hpp` | Typed payload serialization |
| `typed_packet.hpp` | Typed packet construction and decoding |

## Binary representation

Integer fields are serialized explicitly in little-endian byte order. Native C++ structure padding is not included in the serialized representation.

Packet integrity is provided by CRC-16/CCITT-FALSE. COBS encoding provides delimiter-based framing using a terminating zero byte.

CRC provides accidental corruption detection, not authentication.

## Memory ownership

Serialization and framing functions operate on caller-owned buffers. Packet views reference external storage and must not outlive that storage.

Deserialized application objects own their decoded data.

## Verification

The libraries provide independently executable native unit tests and host-side integration tests.

From the repository root:

```sh
cmake -S shared/protocols/tests -B build/protocol_tests
cmake --build build/protocol_tests
ctest --test-dir build/protocol_tests --output-on-failure

cmake -S shared/messaging/tests -B build/messaging_tests
cmake --build build/messaging_tests
ctest --test-dir build/messaging_tests --output-on-failure
```

Native tests do not require Zephyr or physical hardware. Passing native tests does not establish firmware or hardware qualification.