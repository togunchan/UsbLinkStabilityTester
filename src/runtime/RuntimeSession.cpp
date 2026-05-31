#include "usblink/runtime/RuntimeSession.hpp"
#include "usblink/protocol/Packet.hpp"
#include "usblink/protocol/PacketEncoder.hpp"
#include "usblink/protocol/PayloadGenerator.hpp"
#include "usblink/runtime/RuntimeConfig.hpp"
#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>

namespace usblink
{
    RuntimeSession::RuntimeSession(RuntimeConfig config)
        : config_(config), nextSendTime_(std::chrono::steady_clock::now())
    {
    }

    void RuntimeSession::start()
    {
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
        const auto &seq = sequenceTracker_.stats();

        std::cout << "Valid packets: " << protocolStats_.validPackets << '\n';
        std::cout << "Payload bytes: " << protocolStats_.totalPayloadBytes << '\n';
        std::cout << "Lost packets: " << seq.lostPackets << '\n';
        std::cout << "Duplicates/Reordered: " << seq.duplicateOrReorderedPackets << '\n';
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
} // namespace usblink
