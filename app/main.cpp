#include "usblink/cli/CliArguments.hpp"
#include "usblink/runtime/RuntimeConfig.hpp"
#include "usblink/runtime/RuntimeSession.hpp"

int main(int argc, char *argv[])
{
    auto args = usblink::cli::parseArguments(argc, argv);

    usblink::RuntimeConfig cfg;
    cfg.packetCount = args.packetCount;
    cfg.payloadSize = args.payloadSize;
    cfg.sendRateHz = args.sendRateHz;

    usblink::RuntimeSession session(cfg);
    session.start();
}