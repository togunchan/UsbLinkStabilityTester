#if __has_include(<catch2/catch_test_macros.hpp>)
#include <catch2/catch_test_macros.hpp>
#elif __has_include(<catch2/catch.hpp>)
#include <catch2/catch.hpp>
#else
#error "Catch2 headers not found"
#endif

#include "usblink/runtime/RuntimeSummary.hpp"
#include "usblink/validation/IntegrityEvaluator.hpp"
#include "usblink/validation/IntegrityPolicy.hpp"
#include "usblink/validation/IntegrityResult.hpp"

#include <algorithm>
#include <string>

namespace
{
    usblink::validation::IntegrityPolicy makePolicy()
    {
        usblink::validation::IntegrityPolicy policy;
        policy.maxCrcFailures = 1U;
        policy.maxLostPackets = 2U;
        policy.maxMalformedHeaders = 3U;
        policy.maxResyncEvents = 4U;
        policy.maxDuplicateOrReorderedPackets = 5U;
        return policy;
    }

    bool hasReason(const usblink::validation::IntegrityResult &result, const std::string &reason)
    {
        return std::find(result.reasons.begin(), result.reasons.end(), reason) != result.reasons.end();
    }
} // namespace

TEST_CASE("IntegrityEvaluator passes when RuntimeSummary counters are within policy limits",
          "[validation][integrity]")
{
    usblink::RuntimeSummary summary;
    summary.crcFailures = 1U;
    summary.lostPackets = 2U;
    summary.malformedHeaders = 3U;
    summary.resyncEvents = 4U;
    summary.duplicateOrReorderedPackets = 5U;

    const auto result = usblink::validation::evaluateIntegrity(summary, makePolicy());

    REQUIRE(result.verdict == usblink::validation::IntegrityVerdict::Pass);
}

TEST_CASE("IntegrityEvaluator fails when default policy sees a CRC failure",
          "[validation][integrity]")
{
    usblink::validation::IntegrityPolicy policy;

    usblink::RuntimeSummary summary;
    summary.crcFailures = 1U;

    const auto result = usblink::validation::evaluateIntegrity(summary, policy);

    REQUIRE(result.verdict == usblink::validation::IntegrityVerdict::Fail);
    REQUIRE(hasReason(result, "CRC failures detected"));
}

TEST_CASE("IntegrityEvaluator fails when CRC failures exceed policy",
          "[validation][integrity]")
{
    usblink::RuntimeSummary summary;
    summary.crcFailures = 2U;

    const auto result = usblink::validation::evaluateIntegrity(summary, makePolicy());

    REQUIRE(result.verdict == usblink::validation::IntegrityVerdict::Fail);
    REQUIRE(hasReason(result, "CRC failures detected"));
}

TEST_CASE("IntegrityEvaluator fails when lost packets exceed policy",
          "[validation][integrity]")
{
    usblink::RuntimeSummary summary;
    summary.lostPackets = 3U;

    const auto result = usblink::validation::evaluateIntegrity(summary, makePolicy());

    REQUIRE(result.verdict == usblink::validation::IntegrityVerdict::Fail);
    REQUIRE(hasReason(result, "Packet loss detected"));
}

TEST_CASE("IntegrityEvaluator fails when malformed headers exceed policy",
          "[validation][integrity]")
{
    usblink::RuntimeSummary summary;
    summary.malformedHeaders = 4U;

    const auto result = usblink::validation::evaluateIntegrity(summary, makePolicy());

    REQUIRE(result.verdict == usblink::validation::IntegrityVerdict::Fail);
    REQUIRE(hasReason(result, "Malformed headers detected"));
}

TEST_CASE("IntegrityEvaluator fails when resync events exceed policy",
          "[validation][integrity]")
{
    usblink::RuntimeSummary summary;
    summary.resyncEvents = 5U;

    const auto result = usblink::validation::evaluateIntegrity(summary, makePolicy());

    REQUIRE(result.verdict == usblink::validation::IntegrityVerdict::Fail);
    REQUIRE(hasReason(result, "Parser resynchronization events detected"));
}

TEST_CASE("IntegrityEvaluator fails when duplicate or reordered packets exceed policy",
          "[validation][integrity]")
{
    usblink::RuntimeSummary summary;
    summary.duplicateOrReorderedPackets = 6U;

    const auto result = usblink::validation::evaluateIntegrity(summary, makePolicy());

    REQUIRE(result.verdict == usblink::validation::IntegrityVerdict::Fail);
    REQUIRE(hasReason(result, "Duplicate or reordered packets detected"));
}

TEST_CASE("IntegrityEvaluator reports one reason per policy violation",
          "[validation][integrity]")
{
    usblink::RuntimeSummary summary;
    summary.crcFailures = 2U;
    summary.lostPackets = 3U;
    summary.malformedHeaders = 4U;
    summary.resyncEvents = 5U;
    summary.duplicateOrReorderedPackets = 6U;

    const auto result = usblink::validation::evaluateIntegrity(summary, makePolicy());

    REQUIRE(result.verdict == usblink::validation::IntegrityVerdict::Fail);
    REQUIRE(result.reasons.size() == 5U);
    REQUIRE(hasReason(result, "CRC failures detected"));
    REQUIRE(hasReason(result, "Packet loss detected"));
    REQUIRE(hasReason(result, "Malformed headers detected"));
    REQUIRE(hasReason(result, "Parser resynchronization events detected"));
    REQUIRE(hasReason(result, "Duplicate or reordered packets detected"));
}

TEST_CASE("IntegrityEvaluator pass result contains no reasons", "[validation][integrity]")
{
    const usblink::RuntimeSummary summary;

    const auto result = usblink::validation::evaluateIntegrity(summary, makePolicy());

    REQUIRE(result.verdict == usblink::validation::IntegrityVerdict::Pass);
    REQUIRE(result.reasons.empty());
}

TEST_CASE("IntegrityEvaluator treats policy thresholds as inclusive", "[validation][integrity]")
{
    auto policy = makePolicy();

    usblink::RuntimeSummary summary;
    summary.crcFailures = policy.maxCrcFailures;
    summary.lostPackets = policy.maxLostPackets;
    summary.malformedHeaders = policy.maxMalformedHeaders;
    summary.resyncEvents = policy.maxResyncEvents;
    summary.duplicateOrReorderedPackets = policy.maxDuplicateOrReorderedPackets;

    const auto result = usblink::validation::evaluateIntegrity(summary, policy);

    REQUIRE(result.verdict == usblink::validation::IntegrityVerdict::Pass);
    REQUIRE(result.reasons.empty());
}