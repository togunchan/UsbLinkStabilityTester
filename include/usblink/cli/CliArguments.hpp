#pragma once

#include <cstddef>
#include <cstdint>

namespace usblink::cli
{
    struct CliArguments
    {
        uint64_t packetCount{100};
        size_t payloadSize{64};
        uint32_t sendRateHz{10};
    };

    CliArguments parseArguments(int argc, char *argv[]);
} // namespace usblink::cli