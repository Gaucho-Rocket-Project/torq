#ifndef PROTOCOL_INTERFACE_HPP
#define PROTOCOL_INTERFACE_HPP

#include "sensors.hpp"

namespace protocol {

bool valid(const Sensors& sensors);
bool valid(const LoadCell& sample);

} // namespace protocol

#endif // PROTOCOL_INTERFACE_HPP