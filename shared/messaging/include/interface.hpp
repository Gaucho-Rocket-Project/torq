#ifndef MESSAGING_INTERFACE_HPP
#define MESSAGING_INTERFACE_HPP

#include "sensors.hpp"

namespace messaging {

bool valid(const Sensors& sensors);
bool valid(const LoadCell& sample);

} // namespace messaging

#endif // MESSAGING_INTERFACE_HPP