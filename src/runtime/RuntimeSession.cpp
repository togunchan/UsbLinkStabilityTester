#include "usblink/runtime/RuntimeSession.hpp"
#include "usblink/protocol/Packet.hpp"
#include "usblink/protocol/PacketEncoder.hpp"
#include "usblink/protocol/PayloadGenerator.hpp"
#include "usblink/runtime/RuntimeConfig.hpp"
#include "usblink/runtime/RuntimeSession.hpp"
#include "usblink/runtime/RuntimeSummary.hpp"
#include "usblink/validation/IntegrityEvaluator.hpp"
#include "usblink/validation/IntegrityPolicy.hpp"
#include "usblink/validation/IntegrityResult.hpp"
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <ios>
#include <iostream>
#include <thread>

namespace
{
    usblink::validation::IntegrityPolicy makeDefaultIntegrityPolicy()
    {
        usblink::validation::IntegrityPolicy policy;
        policy.maxCrcFailures = 0;
        policy.maxMalformedHeaders = 0;
        policy.maxLostPackets = 0;
        policy.maxDuplicateOrReorderedPackets = 0;
        policy.maxResyncEvents = 0;
        return policy;
    }

    const char *toString(usblink::validation::IntegrityVerdict verdict)
    {
        switch (verdict)
        {
        case usblink::validation::IntegrityVerdict::Pass:
            return "PASS";
        case usblink::validation::IntegrityVerdict::Warning:
            return "WARNING";
        case usblink::validation::IntegrityVerdict::Fail:
            return "FAIL";
        }
        return "UNKNOWN";
    }
} // namespace

namespace usblink
{
    RuntimeSession::RuntimeSession(RuntimeConfig config)
        : config_(config), nextSendTime_(std::chrono::steady_clock::now())
    {
    }

    void RuntimeSession::start()
    {
        startTime_ = std::chrono::steady_clock::now();
        running_ = true;
        run();
    }

    void RuntimeSession::run()
    {
        while (running_)
        {
            senderTick();
            receiverTick();

            if (nextSequence_ >= config_.packetCount)
            {
                running_ = false;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        endTime_ = std::chrono::steady_clock::now();
        printStats();
    }

    void RuntimeSession::generateAndInjectPacket()
    {
        auto payload = protocol::PayloadGenerator::generateIncremental(config_.payloadSize);

        protocol::PacketHeader hdr{};
        hdr.magic = protocol::MAGIC;
        hdr.sequence = nextSequence_++;
        hdr.timestamp = 0;

        auto packet = protocol::encodePacket(hdr, payload);

        const auto rate = config_.sendRateHz == 0 ? 1U : config_.sendRateHz;
        const bool written = ringBuffer_.write(packet);

        if (!written)
        {
            std::cerr << "RingBuffer overflow\n";
            running_ = false;
            return;
        }
        packetsSent_++;
    }

    void RuntimeSession::parseAvailablePackets()
    {
        protocol::PacketHeader parsedHeader{};
        std::vector<uint8_t> parsedPayload;

        while (protocol::tryParsePacket(ringBuffer_, parseState_, workingHeader_, parsedHeader,
                                        parsedPayload, protocolStats_))
        {
            sequenceTracker_.observe(parsedHeader.sequence);
        }
    }

    void RuntimeSession::printStats()
    {
        const auto summary = buildSummary();
        const auto policy = makeDefaultIntegrityPolicy();
        const auto integrity = validation::evaluateIntegrity(summary, policy);

        std::cout << "========== Runtime Summary ==========\n";

        std::cout << "Packets sent: " << summary.packetsSent << '\n';
        std::cout << "Packets received: " << summary.packetsReceived << '\n';

        std::cout << "Valid packets: " << summary.validPackets << '\n';
        std::cout << "Invalid packets: " << summary.invalidPackets << '\n';

        std::cout << "CRC failures: " << summary.crcFailures << '\n';
        std::cout << "Malformed headers: " << summary.malformedHeaders << '\n';

        std::cout << "Resync events: " << summary.resyncEvents << '\n';
        std::cout << "Discarded bytes: " << summary.discardedBytes << '\n';

        std::cout << "Payload bytes: " << summary.payloadBytes << '\n';

        std::cout << "Runtime: " << std::fixed << std::setprecision(2) << summary.runtimeSeconds
                  << " sec" << '\n';
        std::cout << "TX Rate: " << std::fixed << std::setprecision(2) << summary.txRate
                  << " pkt/sec" << '\n';
        std::cout << "RX Rate: " << std::fixed << std::setprecision(2) << summary.rxRate
                  << " pkt/sec" << '\n';

        std::cout << "Lost packets: " << summary.lostPackets << '\n';
        std::cout << "Duplicates/Reordered: " << summary.duplicateOrReorderedPackets << '\n';

        std::cout << "\n========== Validation ==========\n";
        std::cout << "Verdict: " << toString(integrity.verdict) << '\n';

        if (!integrity.reasons.empty())
        {
            std::cout << "Reasons:\n";
            for (const auto &reason : integrity.reasons)
            {
                std::cout << "- " << reason << '\n';
            }
        }
    }

    bool RuntimeSession::isRunning() const noexcept
    {
        return running_;
    }

    const protocol::ProtocolStats &RuntimeSession::protocolStats() const noexcept
    {
        return protocolStats_;
    }

    const protocol::SequenceStats &RuntimeSession::sequenceStats() const noexcept
    {
        return sequenceTracker_.stats();
    }

    void RuntimeSession::senderTick()
    {
        const auto now = std::chrono::steady_clock::now();

        if (now < nextSendTime_)
            return;

        generateAndInjectPacket();

        const auto interval = std::chrono::milliseconds(1000 / config_.sendRateHz);

        nextSendTime_ += interval;
    }

    void RuntimeSession::receiverTick()
    {
        parseAvailablePackets();
    }

    RuntimeSummary RuntimeSession::buildSummary() const
    {
        RuntimeSummary summary;

        const auto &seq = sequenceTracker_.stats();

        summary.packetsSent = packetsSent_;
        summary.packetsReceived = seq.receivedPackets;

        summary.validPackets = protocolStats_.validPackets;
        summary.invalidPackets = protocolStats_.invalidPackets;

        summary.crcFailures = protocolStats_.crcFailures;
        summary.malformedHeaders = protocolStats_.malformedHeaders;

        summary.resyncEvents = protocolStats_.resyncEvents;
        summary.discardedBytes = protocolStats_.discardedBytes;

        summary.payloadBytes = protocolStats_.totalPayloadBytes;

        summary.lostPackets = seq.lostPackets;
        summary.duplicateOrReorderedPackets = seq.duplicateOrReorderedPackets;

        const auto runtime = std::chrono::duration<double>(endTime_ - startTime_);

        summary.runtimeSeconds = runtime.count();

        if (summary.runtimeSeconds > 0.0)
        {
            summary.txRate = static_cast<double>(summary.packetsSent) / summary.runtimeSeconds;

            summary.rxRate = static_cast<double>(summary.packetsReceived) / summary.runtimeSeconds;
        }

        return summary;
    }
} // namespace usblink
