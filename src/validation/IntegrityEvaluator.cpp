#include "usblink/validation/IntegrityEvaluator.hpp"

namespace usblink::validation
{
    IntegrityResult evaluateIntegrity(const RuntimeSummary &summary, const IntegrityPolicy &policy)
    {
        IntegrityResult result;

        if (summary.crcFailures > policy.maxCrcFailures)
        {
            result.verdict = IntegrityVerdict::Fail;
            result.reasons.emplace_back("CRC failures detected");
        }

        if (summary.malformedHeaders > policy.maxMalformedHeaders)
        {
            result.verdict = IntegrityVerdict::Fail;
            result.reasons.emplace_back("Malformed headers detected");
        }

        if (summary.lostPackets > policy.maxLostPackets)
        {
            result.verdict = IntegrityVerdict::Fail;
            result.reasons.emplace_back("Packet loss detected");
        }

        if (summary.duplicateOrReorderedPackets > policy.maxDuplicateOrReorderedPackets)
        {
            result.verdict = IntegrityVerdict::Fail;
            result.reasons.emplace_back("Duplicate or reordered packets detected");
        }

        if (summary.resyncEvents > policy.maxResyncEvents)
        {
            result.verdict = IntegrityVerdict::Fail;
            result.reasons.emplace_back("Parser resynchronization events detected");
        }

        return result;
    }
} // namespace usblink::validation