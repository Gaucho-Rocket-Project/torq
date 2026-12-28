#include "network/ethernet_transport.hpp"

#include <zephyr/kernel.h>
#include <zephyr/sys/byteorder.h>
#include <string.h>
#include <errno.h>

namespace gse::network {

int EthernetTransport::open() {
    if (ready()) {
        return 0;
    }

    socket_fd_ = zsock_socket(
        AF_INET,
        SOCK_DGRAM,
        IPPROTO_UDP
    );

    if (socket_fd_ < 0) {
        return -errno;
    }

    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = htons(local_port_);
    local.sin_addr.s_addr = htonl(INADDR_ANY);

    if (zsock_bind(
            socket_fd_,
            reinterpret_cast<sockaddr*>(&local),
            sizeof(local)) < 0) {
        const int error = -errno;
        close();
        return error;
    }

    ground_address_ = {};
    ground_address_.sin_family = AF_INET;
    ground_address_.sin_port = htons(ground_port_);

    if (zsock_inet_pton(
            AF_INET,
            ground_ip_,
            &ground_address_.sin_addr) != 1) {
        close();
        return -EINVAL;
    }

    return 0;
}

void EthernetTransport::close() {
    if (socket_fd_ >= 0) {
        zsock_close(socket_fd_);
    }
    socket_fd_ = -1;
}

int EthernetTransport::send(const uint8_t* data, size_t length) {
    if (!ready()) {
        return -ENOTCONN;
    }

    const int result = zsock_sendto(
        socket_fd_,
        data,
        length,
        0,
        reinterpret_cast<const sockaddr*>(&ground_address_),
        sizeof(ground_address_)
    );

    if (result < 0) {
        return -errno;
    }

    return result == static_cast<int>(length) ? 0 : -EIO;
}

int EthernetTransport::receive(uint8_t* data, size_t capacity, int timeout_ms) {
    if (!ready()) {
        return -ENOTCONN;
    }

    zsock_pollfd fd{};
    fd.fd = socket_fd_;
    fd.events = ZSOCK_POLLIN;

    const int poll_result = zsock_poll(
        &fd,
        1,
        timeout_ms
    );

    if (poll_result < 0) {
        return -errno;
    }
    if (poll_result == 0) {
        return 0;
    }

    if (fd.revents & (ZSOCK_POLLERR | ZSOCK_POLLHUP | ZSOCK_POLLNVAL)) {
        return -EIO;
    }
    if (!(fd.revents & ZSOCK_POLLIN)) {
        return 0;
    }

    sockaddr_in sender{};
    socklen_t sender_size = sizeof(sender);

    const int count = zsock_recvfrom(
        socket_fd_,
        data,
        capacity,
        0,
        reinterpret_cast<sockaddr*>(&sender),
        &sender_size
    );

    if (count < 0) {
        return -errno;
    }

    // Bench configuration:
    // Accept only the configured ground station IP.
    if (sender.sin_family != AF_INET || sender.sin_addr.s_addr != ground_address_.sin_addr.s_addr) {
        return 0;
    }

    return count;
}

int EthernetTransport::probe(int timeout_ms) {
    if (timeout_ms <= 0) {
        return -EINVAL;
    }

    const int fd = zsock_socket(
        AF_INET,
        SOCK_DGRAM,
        IPPROTO_UDP
    );

    if (fd < 0) {
        const int error = -errno;
        set_reachability(Reachability::Error);
        return error;
    }

    // Close the diagnostic socket and record its final result.
    const auto finish = [&](int result) -> int {
        zsock_close(fd);

        if (result == 0) {
            set_reachability(Reachability::Reachable);
        } else if (result == -ETIMEDOUT) {
            set_reachability(Reachability::TimedOut);
        } else {
            set_reachability(Reachability::Error);
        }

        return result;
    };

    sockaddr_in peer{};
    peer.sin_family = AF_INET;
    peer.sin_port = htons(diagnostic_port_);

    if (zsock_inet_pton(
            AF_INET,
            ground_ip_,
            &peer.sin_addr) != 1) {
        return finish(-EINVAL);
    }

    // Associate this diagnostic socket with a specific peer.
    if (zsock_connect(
            fd,
            reinterpret_cast<const sockaddr*>(&peer),
            sizeof(peer)) < 0) {
        return finish(-errno);
    }

    // Construct the request.
    uint8_t request[12]{};

    memcpy(request, "PING", 4);

    const uint64_t token =
        static_cast<uint64_t>(k_uptime_get());

    sys_put_be64(token, request + 4);

    const int64_t deadline =
        k_uptime_get() + timeout_ms;
    constexpr int64_t retry_interval_ms = 500;
    int64_t next_send = k_uptime_get();

    while (true) {
        const int64_t now = k_uptime_get();
        if (now >= deadline) {
            return finish(-ETIMEDOUT);
        }

        // The peer may still be configuring its address after link-up.
        // Retry within the original deadline, keeping the same probe token.
        if (now >= next_send) {
            const auto sent = zsock_send(
                fd, request, sizeof(request), ZSOCK_MSG_DONTWAIT
            );
            if (sent < 0) {
                const int error = errno;
                if (error != EAGAIN && error != EWOULDBLOCK && error != EINTR) {
                    return finish(-error);
                }
            } else if (sent != sizeof(request)) {
                return finish(-EIO);
            }
            next_send = k_uptime_get() + retry_interval_ms;
        }

        const int64_t wake_at = next_send < deadline ? next_send : deadline;
        const int64_t remaining =
            wake_at - k_uptime_get();

        if (remaining <= 0) {
            continue;
        }

        zsock_pollfd poll_fd{};
        poll_fd.fd = fd;
        poll_fd.events = ZSOCK_POLLIN;

        const int result = zsock_poll(
            &poll_fd,
            1,
            static_cast<int>(remaining)
        );

        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }

            return finish(-errno);
        }

        if (result == 0) {
            continue;
        }

        if (poll_fd.revents &
            (ZSOCK_POLLERR | ZSOCK_POLLHUP | ZSOCK_POLLNVAL)) {
            return finish(-EIO);
        }

        if (!(poll_fd.revents & ZSOCK_POLLIN)) {
            continue;
        }

        uint8_t response[13]{};

        const auto received = zsock_recv(
            fd,
            response,
            sizeof(response),
            ZSOCK_MSG_DONTWAIT
        );

        if (received < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
                continue;
            }

            return finish(-errno);
        }

        if (k_uptime_get() >= deadline) {
            return finish(-ETIMEDOUT);
        }

        if (received != sizeof(request)) {
            continue;
        }

        if (memcmp(response, "PONG", 4) != 0) {
            continue;
        }

        if (memcmp(response + 4, request + 4, 8) != 0) {
            continue;
        }

        return finish(0);
    }
}

}  // namespace gse::network
