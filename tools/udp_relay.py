
#!/usr/bin/env python3

import select
import socket

STM32_IP = "192.168.10.2"
STM32_PORT = 14551

MAC_IP = "192.168.10.1"
MAC_PORT = 14550

GCS_RX_PORT = 14600
RELAY_RX_PORT = 14601

BUFFER_SIZE = 65535


def main():
    # Ethernet-facing socket.
    # Receives MAVLink from the STM32 and sends commands back.
    ethernet = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    ethernet.bind((MAC_IP, MAC_PORT))

    # Loopback socket for commands from Homebrew Python.
    loopback = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    loopback.bind(("127.0.0.1", RELAY_RX_PORT))

    print("UDP relay running", flush=True)
    print(f"STM32: {STM32_IP}:{STM32_PORT}", flush=True)
    print(f"Ethernet: {MAC_IP}:{MAC_PORT}", flush=True)
    print(f"GCS receive: 127.0.0.1:{GCS_RX_PORT}", flush=True)
    print(f"GCS send: 127.0.0.1:{RELAY_RX_PORT}", flush=True)

    try:
        while True:
            ready, _, _ = select.select(
                [ethernet, loopback], [], []
            )

            for sock in ready:
                data, source = sock.recvfrom(BUFFER_SIZE)

                if sock is ethernet:
                    # Accept only packets from our STM32.
                    if source != (STM32_IP, STM32_PORT):
                        continue

                    # Forward STM32 -> pymavlink.
                    loopback.sendto(
                        data,
                        ("127.0.0.1", GCS_RX_PORT)
                    )

                    print(
                        f"STM32 -> GCS: {len(data)} bytes",
                        flush=True
                    )

                else:
                    # Forward pymavlink -> STM32.
                    ethernet.sendto(
                        data,
                        (STM32_IP, STM32_PORT)
                    )

                    print(
                        f"GCS -> STM32: {len(data)} bytes",
                        flush=True
                    )

    except KeyboardInterrupt:
        print("\nRelay stopped")

    finally:
        ethernet.close()
        loopback.close()


if __name__ == "__main__":
    main()