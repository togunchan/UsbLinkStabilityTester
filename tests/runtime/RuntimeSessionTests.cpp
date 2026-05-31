#if __has_include(<catch2/catch_test_macros.hpp>)
#include <catch2/catch_test_macros.hpp>
#elif __has_include(<catch2/catch.hpp>)
#include <catch2/catch.hpp>
#else
#error "Catch2 headers not found"
#endif

#include "usblink/runtime/RuntimeConfig.hpp"
#include "usblink/runtime/RuntimeSession.hpp"

#include <cstddef>
#include <cstdint>

namespace
{
    usblink::RuntimeConfig makeRuntimeConfig(uint64_t packetCount, std::size_t payloadSize)
    {
        usblink::RuntimeConfig cfg;
        cfg.packetCount = packetCount;
        cfg.payloadSize = payloadSize;
        cfg.sendRateHz = 1000U;
        return cfg;
    }

    void requireSuccessfulRuntimeSummary(const usblink::RuntimeSession &session,
                                         uint64_t expectedPacketCount,
                                         std::size_t expectedPayloadSize)
    {
        auto summary = session.buildSummary();

        REQUIRE(summary.packetsSent == expectedPacketCount);
        REQUIRE(summary.packetsReceived == expectedPacketCount);
        REQUIRE(summary.validPackets == expectedPacketCount);
        REQUIRE(summary.invalidPackets == 0U);
        REQUIRE(summary.payloadBytes == expectedPacketCount * expectedPayloadSize);
        REQUIRE(summary.lostPackets == 0U);
        REQUIRE(summary.duplicateOrReorderedPackets == 0U);
        REQUIRE(summary.runtimeSeconds > 0.0);
        REQUIRE(summary.txRate > 0.0);
        REQUIRE(summary.rxRate > 0.0);
    }
} // namespace

TEST_CASE("RuntimeSession processes the configured packet flow successfully", "[runtime][session]")
{
    constexpr uint64_t expectedPacketCount = 100U;
    constexpr std::size_t expectedPayloadSize = 64U;

    usblink::RuntimeConfig cfg = makeRuntimeConfig(expectedPacketCount, expectedPayloadSize);

    usblink::RuntimeSession session(cfg);

    REQUIRE_NOTHROW(session.start());

    const usblink::protocol::ProtocolStats &protocolStats = session.protocolStats();
    const usblink::protocol::SequenceStats &sequenceStats = session.sequenceStats();

    REQUIRE_FALSE(session.isRunning());
    REQUIRE(protocolStats.parsedPackets == expectedPacketCount);
    REQUIRE(protocolStats.validPackets == expectedPacketCount);
    REQUIRE(protocolStats.totalPayloadBytes == expectedPacketCount * expectedPayloadSize);
    REQUIRE(sequenceStats.receivedPackets == expectedPacketCount);
    REQUIRE(sequenceStats.lostPackets == 0U);
    REQUIRE(sequenceStats.duplicateOrReorderedPackets == 0U);

    requireSuccessfulRuntimeSummary(session, expectedPacketCount, expectedPayloadSize);
}

TEST_CASE("RuntimeSession uses RuntimeConfig packet count and payload size",
          "[runtime][session][config]")
{
    constexpr uint64_t expectedPacketCount = 25U;
    constexpr std::size_t expectedPayloadSize = 128U;

    usblink::RuntimeConfig cfg = makeRuntimeConfig(expectedPacketCount, expectedPayloadSize);

    usblink::RuntimeSession session(cfg);

    REQUIRE_NOTHROW(session.start());

    const usblink::protocol::ProtocolStats &protocolStats = session.protocolStats();
    const usblink::protocol::SequenceStats &sequenceStats = session.sequenceStats();

    REQUIRE_FALSE(session.isRunning());
    REQUIRE(protocolStats.validPackets == expectedPacketCount);
    REQUIRE(protocolStats.parsedPackets == expectedPacketCount);
    REQUIRE(sequenceStats.receivedPackets == expectedPacketCount);
    REQUIRE(protocolStats.totalPayloadBytes == expectedPacketCount * expectedPayloadSize);
    REQUIRE(sequenceStats.lostPackets == 0U);
    REQUIRE(sequenceStats.duplicateOrReorderedPackets == 0U);

    requireSuccessfulRuntimeSummary(session, expectedPacketCount, expectedPayloadSize);
}
