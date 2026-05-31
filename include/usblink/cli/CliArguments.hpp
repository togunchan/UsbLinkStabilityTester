#pragma once

#include <cstddef>
#include <cstdint>

namespace usblink::cli
{
    struct CliArguments
    {
        uint64_t packetCount{100};
        std::size_t payloadSize{64};
    };

    CliArguments parseArguments(int argc, char *argv[]);
} // namespace usblink::cli