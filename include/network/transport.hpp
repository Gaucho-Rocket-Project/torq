#ifndef NETWORK_TRANSPORT_H
#define NETWORK_TRANSPORT_H

#include <stddef.h>
#include <stdint.h>

namespace gse::network {

// One packet = one complete MAVLink frame, on any transport.
// receive(): >0 bytes received, 0 timeout/no data,
//            <0 error (negative errno).
class Transport {
public:
    virtual ~Transport() = default;

    virtual const char* name() const = 0;

    virtual int open() = 0;
    virtual void close() = 0;

    virtual bool ready() const = 0;

    virtual int send(const uint8_t* data, size_t length) = 0;
    virtual int receive(uint8_t* data, size_t capacity, int timeout_ms) = 0;
};

}  // namespace gse::network

#endif // NETWORK_TRANSPORT_H