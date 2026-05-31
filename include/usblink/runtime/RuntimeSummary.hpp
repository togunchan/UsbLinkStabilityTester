#pragma once

#include <cstdint>

namespace usblink
{
    struct RuntimeSummary
    {
        uint64_t packetsSent{0};
        uint64_t packetsReceived{0};

        uint64_t validPackets{0};
        uint64_t invalidPackets{0};

        uint64_t crcFailures{0};
        uint64_t malformedHeaders{0};

        uint64_t resyncEvents{0};
        uint64_t discardedBytes{0};

        uint64_t payloadBytes{0};

        uint64_t lostPackets{0};
        uint64_t duplicateOrReorderedPackets{0};

        double runtimeSeconds{0.0};

        double txRate{0.0};
        double rxRate{0.0};
    };
} // namespace usblink