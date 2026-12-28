import socket

HOST = "192.168.10.1"
PORT = 14560

with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
    sock.bind((HOST, PORT))

    print(f"Diagnostic responder listening on {HOST}:{PORT}")

    while True:
        data, address = sock.recvfrom(1024)

        if len(data) != 12 or data[:4] != b"PING":
            continue

        sock.sendto(b"PONG" + data[4:], address)

        print(f"Responded to diagnostic request from {address}")
