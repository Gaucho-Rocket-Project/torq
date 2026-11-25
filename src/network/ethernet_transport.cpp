#include "network/ethernet_transport.hpp"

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

}  // namespace gse::network
