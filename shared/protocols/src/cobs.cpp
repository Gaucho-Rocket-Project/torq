#include "cobs.hpp"
#include "cobs.h"

#include <errno.h>
#include <limits.h>

namespace protocol::cobs {
namespace {

int translate_error(cobs_ret_t result)
{
    switch (result) {
        case COBS_RET_SUCCESS:
            return 0;

        case COBS_RET_ERR_BAD_ARG:
            return -EINVAL;

        case COBS_RET_ERR_BAD_PAYLOAD:
            return -EBADMSG;

        case COBS_RET_ERR_EXHAUSTED:
            return -ENOSPC;

        default:
            return -EIO;
    }
}

} // namespace
} // namespace protocol::cobs