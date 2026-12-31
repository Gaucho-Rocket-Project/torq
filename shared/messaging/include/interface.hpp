#ifndef MESSAGING_INTERFACE_HPP
#define MESSAGING_INTERFACE_HPP

#include "messages.hpp"
#include "sensors.hpp"

namespace messaging {

bool valid(const Sensors& sensors);
bool valid(const LoadCell& sample);
bool valid(const Message& message);
bool valid(const Status& status);

} // namespace messaging

#endif // MESSAGING_INTERFACE_HPP