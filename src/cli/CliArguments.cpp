#include "usblink/cli/CliArguments.hpp"
#include <cstdint>
#include <string>

namespace usblink::cli
{
    CliArguments parseArguments(int argc, char *argv[])
    {
        CliArguments args;

        for (int i = 0; i < argc; ++i)
        {
            const std::string current = argv[i];
            if (current == "--count" && (i + 1) < argc)
            {
                args.packetCount = static_cast<uint64_t>(std::stoull(argv[++i]));
            }
            else if (current == "--payload-size" && (i + 1) < argc)
            {
                args.payloadSize = static_cast<std::size_t>(std::stoull(argv[++i]));
            }
            else if (current == "--rate" && (i + 1) < argc)
            {
                args.sendRateHz = static_cast<uint32_t>(std::stoul(argv[++i]));
            }
        }
        return args;
    }
} // namespace usblink::cli