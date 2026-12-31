#include "daq/link.hpp"

#include <zephyr/shell/shell.h>
#include <errno.h>

namespace {
int request(const shell* sh, messaging::Command command)
{
    uint32_t id;
    const int ret = gse::daq::send(command, id);
    if (ret == -EBUSY) {
        shell_error(sh, "A DAQ operation is pending; retry from its originating interface or wait for its reply.");
    } else if (ret < 0) {
        shell_error(sh, "DAQ command could not be sent: %d", ret);
    }
    return ret;
}

int start(const shell* sh, size_t, char**)
{
    return request(sh, messaging::Command::START_LOGGING);
}

int stop(const shell* sh, size_t, char**)
{
    return request(sh, messaging::Command::STOP_LOGGING);
}

int status(const shell* sh, size_t, char**)
{
    return request(sh, messaging::Command::STATUS);
}

int eject(const shell* sh, size_t, char**)
{
    return request(sh, messaging::Command::EJECT_SD);
}
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_daq,
    SHELL_CMD_ARG(start, NULL, "Start DAQ logging; replies appear in the log.", start, 1, 0),
    SHELL_CMD_ARG(stop, NULL, "Stop DAQ logging; keep the SD card mounted.", stop, 1, 0),
    SHELL_CMD_ARG(eject, NULL, "Stop logging and eject SD; wait for COMPLETED,SUCCESS.", eject, 1, 0),
    SHELL_CMD_ARG(status, NULL, "Query heartbeat, DAQ state, SD and log folder.", status, 1, 0),
    SHELL_SUBCMD_SET_END
);

SHELL_CMD_REGISTER(daq, &sub_daq, "DAQ commands over UART.", NULL);
