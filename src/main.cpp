#include <zephyr/logging/log.h>

#include "bsp.hpp"

#include "control/gse_controller.hpp"
#include "network/transport_manager.hpp"
#include "network/mavlink_service.hpp"

LOG_MODULE_REGISTER(gse, LOG_LEVEL_INF);

int main() {
    LOG_INF("GSE Firmware Starting");

    const int bsp_result = gse::bsp::initialize();

    if (bsp_result != 0) {
        LOG_ERR(
            "BSP initialization failed: %d",
            bsp_result
        );
        return bsp_result;
    }

    using gse::control::GseController;
    const int control_result = gse::control::controller().initialize(
        *gse::bsp::servos[GseController::FILL_SERVO_INDEX],
        *gse::bsp::servos[GseController::SRV_SERVO_INDEX],
        gse::bsp::igniter
    );

    if (control_result != 0) {
        LOG_ERR("GSE controller initialization failed: %d", control_result);
        return control_result;
    }

    gse::bsp::setGreenLed(true);
    gse::bsp::setYellowLed(false);

    gse::network::TransportManager transports;

    const int network_result = transports.initialize();

    if (network_result != 0) {
        LOG_ERR("No transport available: %d", network_result);
        return network_result;
    }

    LOG_INF("Using %s", transports.active()->name());

    gse::network::MavlinkService service(transports);
    service.run();
}
