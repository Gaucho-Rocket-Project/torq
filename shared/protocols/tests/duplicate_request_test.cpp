#include "demo_protocol.hpp"

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <set>

using namespace protocol;

namespace {

class MockPreviewService {
public:
    bool submit(const char* text)
    {
        Message message{};

        if (!decode(text, strlen(text), message)) {
            return false;
        }

        if (message.type != MessageType::REQUEST) {
            return false;
        }

        const bool first_seen =
            observed_ids_.insert(message.request_id).second;

        if (!first_seen) {
            printf("Duplicate: %u\n", message.request_id);
            return false;
        }

        ++preview_count_;

        printf("Mock preview: %u\n", message.request_id);

        return true;
    }

    size_t execution_count() const
    {
        return preview_count_;
    }

private:
    std::set<uint32_t> observed_ids_;
    size_t preview_count_ = 0;
};

} // namespace

int main()
{
    MockPreviewService mock;

    // First request.
    assert(mock.submit("42,REQUEST,NONE"));
    assert(mock.execution_count() == 1);

    // Duplicate request.
    assert(!mock.submit("42,REQUEST,NONE"));
    assert(mock.execution_count() == 1);

    // New request.
    assert(mock.submit("43,REQUEST,NONE"));
    assert(mock.execution_count() == 2);

    // Duplicate with a different line terminator.
    assert(!mock.submit("43,REQUEST,NONE\r\n"));
    assert(mock.execution_count() == 2);

    // Malformed request.
    assert(!mock.submit("INVALID"));
    assert(mock.execution_count() == 2);

    // Response rather than request.
    assert(!mock.submit("44,COMPLETED,SUCCESS"));
    assert(mock.execution_count() == 2);

    // New valid request.
    assert(mock.submit("44,REQUEST,NONE"));
    assert(mock.execution_count() == 3);

    printf("\nAll duplicate request tests passed\n");

    return 0;
}