#include "usblink/runtime/RuntimeConfig.hpp"
#include "usblink/runtime/RuntimeSession.hpp"

int main()
{
    usblink::RuntimeConfig config;
    usblink::RuntimeSession session(config);
    session.start();

    return 0;
}