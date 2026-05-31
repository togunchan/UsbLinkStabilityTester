#pragma once

#include "usblink/core/RingBuffer.hpp"
#include "usblink/protocol/Packet.hpp"
#include "usblink/protocol/PacketEncoder.hpp"
#include "usblink/protocol/ProtocolStats.hpp"
#include "usblink/protocol/SequenceTracker.hpp"
#include "usblink/runtime/RuntimeConfig.hpp"
#include "usblink/runtime/RuntimeSummary.hpp"

#include <chrono>
#include <cstdint>

namespace usblink
{
    class RuntimeSession
    {
    public:
        explicit RuntimeSession(RuntimeConfig config);

        void start();
        void stop();
        void run();
        void generateAndInjectPacket();
        void parseAvailablePackets();
        void printStats();

        [[nodiscard]] bool isRunning() const noexcept;
        [[nodiscard]] const protocol::ProtocolStats &protocolStats() const noexcept;
        [[nodiscard]] const protocol::SequenceStats &sequenceStats() const noexcept;
        [[nodiscard]] RuntimeSummary buildSummary() const;

    private:
        void senderTick();
        void receiverTick();

        bool running_{false};
        core::RingBuffer ringBuffer_{8192};
        protocol::ParseState parseState_{protocol::ParseState::SeekMagic};
        protocol::PacketHeader workingHeader_{};
        protocol::ProtocolStats protocolStats_{};
        protocol::SequenceTracker sequenceTracker_{};
        uint32_t nextSequence_{0};
        RuntimeConfig config_;
        std::chrono::steady_clock::time_point nextSendTime_;
        uint64_t packetsSent_{0};
        std::chrono::steady_clock::time_point startTime_;
        std::chrono::steady_clock::time_point endTime_;
    };
} // namespace usblink
