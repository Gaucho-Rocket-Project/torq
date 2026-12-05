#include "demo_protocol.hpp"
#include <cassert>
#include <cerrno>
#include <cstring>
#include <cstdio>
#include <string>

int main()
{
    char frame[128];
    protocol::Status status;
    status.request_id = UINT32_MAX;
    status.state = protocol::DaqState::LOGGING;
    status.sd_mounted = true;
    std::strcpy(status.folder, "/SD:/0123456789abcdef0123456789abcdef");
    status.error = INT32_MIN;
    status.sd_error = INT32_MAX;
    int length = protocol::encode(status, frame, sizeof(frame));
    assert(length > 0 && length < 128);
    protocol::Status decoded;
    assert(protocol::decode(frame, length, decoded));
    assert(decoded.request_id == status.request_id && decoded.state == status.state);
    assert(decoded.sd_mounted && std::strcmp(decoded.folder, status.folder) == 0);
    assert(decoded.error == INT32_MIN && decoded.sd_error == INT32_MAX);
    assert(protocol::encode(status, frame, 2) == -ENOSPC);
    assert(protocol::encode(status, nullptr, 0) == -EINVAL);
    const char* valid = "1,STATUS,EJECTED,UNMOUNTED,NONE,0,0\r\n";
    assert(protocol::decode(valid, std::strlen(valid), decoded));
    assert(!decoded.sd_mounted && decoded.folder[0] == 0);
    const char* invalid[] = {
        "4294967296,STATUS,IDLE,UNMOUNTED,NONE,0,0\n",
        "1,STATUS,BAD,UNMOUNTED,NONE,0,0\n",
        "1,STATUS,IDLE,BAD,NONE,0,0\n",
        "1,STATUS,IDLE,UNMOUNTED,NONE,2147483648,0\n",
        "1,STATUS,IDLE,UNMOUNTED,NONE,-2147483649,0\n",
        "1,STATUS,IDLE,UNMOUNTED,NONE,-,0\n",
        "1,STATUS,IDLE,UNMOUNTED,NONE,0,0,EXTRA\n",
        "1,STATUS,IDLE,UNMOUNTED,,0,0\n",
        "1,STATUS,IDLE,MOUNTED,/bad/path,0,0\n",
        "1,STATUS,IDLE,MOUNTED,NONE,0\n",
    };
    for (const char* text : invalid) {
        assert(!protocol::decode(text, std::strlen(text), decoded));
        assert(decoded.request_id == 1 && decoded.state == protocol::DaqState::EJECTED);
    }
    std::string nul = "1,STATUS,IDLE,UNMOUNTED,NONE,0,0";
    nul += '\0'; nul += "junk\n";
    assert(!protocol::decode(nul.data(), nul.size(), decoded));
    std::memset(status.folder, 'x', sizeof(status.folder));
    assert(protocol::encode(status, frame, sizeof(frame)) == -EINVAL);
    protocol::Message request{7, protocol::MessageType::REQUEST, protocol::Result::NONE,
                              protocol::Command::STATUS};
    length = protocol::encode(request, frame, sizeof(frame));
    protocol::Message roundtrip{};
    assert(protocol::decode(frame, length, roundtrip));
    assert(roundtrip.command == protocol::Command::STATUS);
    std::puts("Status protocol tests passed");
}
