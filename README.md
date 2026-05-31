# UsbLinkStabilityTester

`UsbLinkStabilityTester` is a C++20 USB/serial diagnostics project focused on deterministic generation, reconstruction, and validation of packet streams over unreliable byte-oriented transports.

The current `v0.3.0` focus adds a configurable runtime layer on top of the protocol layer: synthetic packet generation, scheduled sender/receiver ticks, CLI-configured runtime settings, and runtime summaries that combine protocol and sequence statistics.

## Current Scope

### Runtime

- RuntimeSession-driven packet generation and in-process loopback through `RingBuffer`.
- RuntimeConfig-controlled packet count, payload size, and send rate.
- CLI flags for packet count, payload size, and send rate.
- RuntimeSummary aggregation for sent/received packets, parser statistics, sequence statistics, runtime duration, and TX/RX rates.
- Sender scheduling through `senderTick()` and `sendRateHz`.
- Runtime metrics for duration, TX rate, and RX rate.

### Protocol

- Deterministic packet framing over raw USB/serial byte streams.
- Stateful parser with explicit recovery states.
- RingBuffer-backed stream ingestion.
- Fragmentation-aware parsing across arbitrary read boundaries.
- CRC32 validation before packet acceptance.
- One-byte sliding resynchronization after corruption.
- Partial magic preservation across fragmented reads.
- Payload-size rejection for malformed headers.
- Protocol-level counters for valid traffic, invalid traffic, CRC failures, malformed headers, resynchronization, discarded bytes, and payload throughput.
- Sequence tracking for loss, duplicate, and reordered packet detection.

The project is intentionally validation-oriented. The runtime is tested through configurable packet flow, summary metrics, protocol statistics, and sequence statistics. The parser internals are also tested against stream behavior that serial systems actually produce: partial frames, noise before valid packets, corrupted headers, CRC mismatches, back-to-back packets, and magic-byte patterns inside payloads.

## Architecture

```text
CLI / Application
          |
          v
RuntimeSession
  owns:
  - RuntimeConfig
  - RingBuffer
  - ParseState
  - ProtocolStats
  - SequenceTracker

  orchestrates:
  - senderTick()
  - receiverTick()
          |
          +--> PayloadGenerator
          +--> PacketEncoder
          +--> Packet Parser
          +--> RuntimeSummary
```

The current application runs an in-process diagnostics flow: generated payloads are encoded as protocol packets, written to a `RingBuffer`, parsed back through the stream parser, observed by `SequenceTracker`, and summarized by `RuntimeSummary`.

The transport layer remains available as the byte-stream abstraction for serial devices, with a POSIX backend in the current tree. It is not yet wired into the default runtime loop.

## Application Flow

The main user-facing workflow is:

```text
RuntimeConfig -> RuntimeSession -> RuntimeSummary
```

The executable entry point parses CLI arguments into `RuntimeConfig`, constructs a `RuntimeSession`, and starts the session. `RuntimeSession` owns the parser state required for the default diagnostics loop: `RingBuffer`, `ParseState`, working `PacketHeader`, `ProtocolStats`, and `SequenceTracker`.

```text
RuntimeSession
  senderTick:
    PayloadGenerator -> PacketEncoder -> RingBuffer
  receiverTick:
    RingBuffer -> Packet Parser -> SequenceTracker
  summary:
    ProtocolStats + SequenceStats + runtime timing -> RuntimeSummary
```

Runtime behavior:

- `RuntimeConfig::packetCount` controls how many packets the session sends before stopping.
- `RuntimeConfig::payloadSize` controls the generated incremental payload size.
- `RuntimeConfig::sendRateHz` controls sender scheduling.
- `senderTick()` emits a packet only when `std::chrono::steady_clock::now()` reaches `nextSendTime_`.
- After each send, `nextSendTime_` advances by `1000 / sendRateHz` milliseconds.
- `receiverTick()` drains all currently parseable packets from the ring buffer.
- The main runtime loop sleeps for 1 ms per iteration, records start/end time, then prints a runtime summary.

The synthetic runtime uses deterministic incremental payloads and sequence numbers. Users of the default application flow do not call `tryParsePacket()` directly; parsing is part of the runtime's internal receive path.

## Runtime Configuration

Default configuration:

```text
packetCount  100
payloadSize  64 bytes
sendRateHz   10 packets/sec
```

CLI options:

```bash
./build/usblink_app --count 25 --payload-size 128 --rate 1000
```

Supported flags:

```text
--count         number of packets to generate
--payload-size  generated payload size in bytes
--rate          sender rate in packets per second
```

The CLI parser maps values directly into `RuntimeConfig`. Use a positive `--rate` value.

## Protocol Frame

Each packet is serialized as:

```text
[PacketHeader][payload]
```

`PacketHeader` is packed to keep the wire layout deterministic:

```text
Offset  Size  Field
0       4     magic
4       4     sequence
8       8     timestamp
16      4     payloadSize
20      4     crc
```

The CRC is calculated over the packed header with `crc` zeroed, followed by the payload. The parser accepts a packet only after the computed CRC matches the received CRC.

Current protocol constraints:

- `MAGIC`: `0xAABBCCDD`
- `MAX_PAYLOAD_SIZE`: `4096` bytes
- Wire byte order follows the native layout of the current implementation.

## Parser State Machine

The parser is the protocol engine used by `RuntimeSession`. It operates on a rolling `RingBuffer` and explicit `ParseState` owned by the runtime:

```text
SeekMagic -> WaitHeader -> WaitPayload -> Validate
     ^                                      |
     |                                      |
     +----------- recovery / accept --------+
```

State responsibilities:

- `SeekMagic`: scan the stream for the packet magic value. If no full magic exists, discard bytes while preserving the last three bytes so a fragmented magic sequence can complete on a later read.
- `WaitHeader`: wait until a full `PacketHeader` is buffered, then copy it into parser working state.
- `WaitPayload`: wait until the entire payload declared by `payloadSize` is buffered.
- `Validate`: compute CRC over the candidate frame. On success, emit one validated packet and consume the full frame. On failure, consume one byte and return to `SeekMagic`.

`tryParsePacket()` returns at most one packet per call. `RuntimeSession::receiverTick()` calls it repeatedly until no complete packet is available, then passes validated sequence numbers to `SequenceTracker`. This keeps parser state ownership inside the runtime while preserving deterministic parser behavior for lower-level tests.

## Recovery Semantics

The parser is self-recovering by design:

- Garbage before a valid magic value is discarded and counted.
- CRC failure consumes one byte, then resumes scanning.
- Oversized `payloadSize` is treated as a malformed header and resynchronized.
- When no complete magic is found, the parser preserves the final `sizeof(uint32_t) - 1` bytes to avoid discarding a magic sequence split across reads.
- Payload bytes are not scanned for magic while a candidate frame is incomplete or awaiting CRC validation.

This recovery policy is conservative. It favors deterministic alignment recovery over aggressive frame skipping, which reduces the chance of stepping over the next valid packet after corruption.

## Deterministic Parsing Philosophy

The protocol layer treats serial input as an arbitrary byte stream, not as message-delimited reads. A valid packet is emitted only when all of the following are true:

- a magic-aligned candidate exists,
- the full packed header is available,
- `payloadSize` is within the configured bound,
- the full declared payload is available,
- the CRC validates against the exact candidate frame.

All rejection paths have explicit consumption behavior and update observability counters. This makes parser behavior reproducible under tests and useful for long-running diagnostics.

## Observability Metrics

`RuntimeSession` is the primary observability boundary for the application. It exposes `protocolStats()` and `sequenceStats()` for direct inspection, and `buildSummary()` for the combined runtime view.

`ProtocolStats` is updated by the parser and retained by the runtime:

```text
parsedPackets       accepted packets emitted by the parser
validPackets        CRC-valid packets
invalidPackets      rejected candidate frames
crcFailures         candidate frames rejected by CRC
malformedHeaders    headers rejected before payload validation
resyncEvents        parser realignment events
discardedBytes      bytes consumed during recovery
bytesReceived       caller-owned ingress counter
totalPayloadBytes   accepted payload bytes
```

`bytesReceived` is provided for future transport integration; the parser does not own transport reads and therefore does not increment it internally in the current runtime loop.

`RuntimeSummary` returns:

```text
packetsSent
packetsReceived
validPackets
invalidPackets
crcFailures
malformedHeaders
resyncEvents
discardedBytes
payloadBytes
lostPackets
duplicateOrReorderedPackets
runtimeSeconds
txRate
rxRate
```

`printStats()` prints the same summary after a runtime session completes.

## Sequence Tracking

`SequenceTracker` observes validated packet sequence numbers after parsing. It maintains:

```text
receivedPackets                 valid in-order or forward-progress packets
lostPackets                     gaps between expected and observed sequence
duplicateOrReorderedPackets     sequence values older than expected
expectedSequence                next sequence number expected
```

The first observed packet initializes the tracker. Forward gaps increase `lostPackets`; older sequence values are counted as duplicates or reordering and do not advance the expected sequence. `uint32_t` wraparound is handled by normal unsigned arithmetic for the next expected value.

## Validation

Catch2 coverage currently exercises:

### Runtime Validation

- RuntimeSession protocol and sequence statistics for the configured runtime flow.
- RuntimeSummary fields for packet counts, payload bytes, loss/reordering, runtime duration, and TX/RX rates.
- packet count configuration controlling generated packet volume,
- payload size configuration controlling accepted payload byte totals,
- runtime metrics for duration, TX rate, and RX rate.

### Protocol Validation

- complete valid packets,
- partial headers,
- partial payloads,
- byte-by-byte and chunked stream arrival,
- back-to-back packets,
- zero-length payloads,
- payloads at `MAX_PAYLOAD_SIZE`,
- large payload streams,
- garbage before valid packets,
- deterministic random noise between packets,
- CRC failure and recovery,
- multiple consecutive CRC failures,
- corrupted header fields,
- malformed oversized payload headers,
- partial magic preservation,
- magic bytes embedded inside payloads,
- parser metrics accounting,
- sequence tracking for normal flow, gaps, duplicates, reordering, and wraparound.

## Build

```bash
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
```

## Run Application

```bash
./build/usblink_app
./build/usblink_app --count 25 --payload-size 128 --rate 1000
```

## Run Tests

```bash
ctest --test-dir build --output-on-failure
```

## Documentation

- [Protocol Layer](docs/protocol-layer.md)
- [Serial Frame](docs/serial_frame.md)
- [Transport Design](docs/transport_design.md)

## Roadmap

- Integrate the runtime loop with real serial transports.
- Add fault-injection and soak-test scenarios.
- Add additional transport backends behind `ISerialTransport`.
