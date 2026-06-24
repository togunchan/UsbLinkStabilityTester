#pragma once

#include "usblink/runtime/RuntimeSummary.hpp"
#include "usblink/validation/IntegrityPolicy.hpp"
#include "usblink/validation/IntegrityResult.hpp"

namespace usblink::validation
{
    IntegrityResult evaluateIntegrity(const RuntimeSummary &summary, const IntegrityPolicy &policy);
}