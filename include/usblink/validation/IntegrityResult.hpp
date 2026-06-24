#pragma once

#include <string>
#include <vector>

namespace usblink::validation
{
    enum class IntegrityVerdict
    {
        Pass,
        Warning,
        Fail
    };

    struct IntegrityResult
    {
        IntegrityVerdict verdict{IntegrityVerdict::Pass};
        std::vector<std::string> reasons;
    };
}