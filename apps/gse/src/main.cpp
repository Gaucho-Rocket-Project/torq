#include <zephyr/logging/log.h>

#include "bsp.hpp"
#include "control/relay.hpp"
#include "daq/link.hpp"

#include "network/transport_manager.hpp"
#include "network/mavlink_service.hpp"

// Allow the peer to finish address configuration after Ethernet link-up.
#define ETHERNET_TIMEOUT 5000

LOG_MODULE_REGISTER(gse, LOG_LEVEL_INF);

int main() {
    LOG_INF("GSE Firmware Starting");

    // const int relay_result = gse::relay::initialize();
    // if (relay_result != 0) {
    //     LOG_ERR("Relay GPIO initialization failed: %d", relay_result);
    //     return relay_result;
    // }

    // const int daq_result = gse::daq::initialize();
    // if (daq_result < 0) {
    //     LOG_ERR("DAQ UART initialization failed: %d", daq_result);
    // }

    const int bsp_result = gse::bsp::initialize();

    if (bsp_result != 0) {
        LOG_ERR(
            "BSP initialization failed: %d",
            bsp_result
        );
        return bsp_result;
    }

    gse::bsp::setGreenLed(true);
    gse::bsp::setYellowLed(false);

    gse::network::TransportManager transports;

    const int network_result = transports.initialize(ETHERNET_TIMEOUT);

    if (network_result != 0) {
        LOG_ERR("No transport available: %d", network_result);
        return network_result;
    }

    LOG_INF("Using %s", transports.active()->name());

    gse::network::MavlinkService service(transports);
    service.run();
}
