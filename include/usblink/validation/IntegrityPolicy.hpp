#pragma once

#include <cstdint>

namespace usblink::validation
{
    struct IntegrityPolicy
    {
        uint64_t maxCrcFailures{0};
        uint64_t maxMalformedHeaders{0};
        uint64_t maxLostPackets{0};
        uint64_t maxDuplicateOrReorderedPackets{0};
        uint64_t maxResyncEvents{0};
    };
} // namespace usblink::validation