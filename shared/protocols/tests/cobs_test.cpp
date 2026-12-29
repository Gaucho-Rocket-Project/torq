#include "cobs.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdint>

static void test_embedded_zero()
{
    const uint8_t input[] = {
        0xAB, 0x00, 0xCD
    };

    const uint8_t expected[] = {
        0x02, 0xAB, 0x02, 0xCD, 0x00
    };

    uint8_t encoded[32]{};
    size_t encoded_length = 0;

    const auto result = cobs_encode(
        input,
        sizeof(input),
        encoded,
        sizeof(encoded),
        &encoded_length
    );

    assert(result == COBS_RET_SUCCESS);
    assert(encoded_length == sizeof(expected));
    assert(memcmp(encoded, expected, sizeof(expected)) == 0);
}

int main()
{
    test_embedded_zero();

    printf("COBS tests passed\n");

    return 0;
}