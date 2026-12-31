#ifndef PROTOCOL_INTERFACE_HPP
#define PROTOCOL_INTERFACE_HPP

#include "sensors.hpp"

namespace messaging {

bool valid(const Sensors& sensors);
bool valid(const LoadCell& sample);

} // namespace messaging

#endif // PROTOCOL_INTERFACE_HPP