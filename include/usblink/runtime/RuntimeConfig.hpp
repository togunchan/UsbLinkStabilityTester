#pragma once

#include <cstddef>
#include <cstdint>

namespace usblink
{
    struct RuntimeConfig
    {
        uint64_t packetCount{100};
        std::size_t payloadSize{64};
    };
} // namespace usblink