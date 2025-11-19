# Robust Framing Protocol Implementation Plan

## Goal
Develop a C++11 framing component to transport application messages over a TCP stream. The component must handle stream corruption (byte loss/reordering) and recover synchronization.

## Protocol Design
To ensure robustness against arbitrary byte errors, we cannot rely solely on a length field. We need a Sync Marker and Checksums.

**Frame Format:**
```
| SYNC (2B) | LENGTH (4B) | H_CRC (1B) | PAYLOAD (N bytes) | P_CRC (4B) |
```

- **SYNC**: `0xFA 0xF3` (Magic Word)
- **LENGTH**: 4-byte Big Endian (Payload size)
- **H_CRC**: CRC8 of the Length field (protects against reading garbage length)
- **PAYLOAD**: Application Message (which itself is Len+Data, but we treat it as opaque bytes)
- **P_CRC**: CRC32 of the Payload

**Overhead**: 11 bytes per frame.

## Proposed Changes

### Core Components

#### [NEW] [FrameDef.h](file:///c:/Users/cb/code/frameproto/FrameDef.h)
- Constants: `SYNC_WORD`, `MAX_FRAME_SIZE`.
- Structs: `FrameHeader`.

#### [NEW] [CRC.h](file:///c:/Users/cb/code/frameproto/CRC.h)
- `uint8_t crc8(const uint8_t* data, size_t len)`
- `uint32_t crc32(const uint8_t* data, size_t len)`

#### [NEW] [FrameSender.h](file:///c:/Users/cb/code/frameproto/FrameSender.h)
- Class `FrameSender`
- Method `std::vector<uint8_t> buildFrame(const std::vector<uint8_t>& payload)`
- Appends Sync, Length, H_CRC, Payload, P_CRC.

#### [NEW] [FrameReceiver.h](file:///c:/Users/cb/code/frameproto/FrameReceiver.h)
- Class `FrameReceiver`
- Interface:
    - `using Callback = std::function<void(const std::vector<uint8_t>&)>`
    - `void onDataReceived(const uint8_t* data, size_t len)`
- Logic (State Machine):
    - **Fast Path (Optimistic)**:
        - Expect `SYNC` word at current position.
        - Read Header (Sync + Length + H_CRC).
        - Verify `SYNC` matches and `H_CRC` is valid.
        - If valid: Read Payload + `P_CRC`. Verify `P_CRC`.
            - If `P_CRC` valid: Dispatch callback, wait for next frame (Fast Path).
            - If `P_CRC` invalid: Enter **Resync Mode**.
        - If invalid (Wrong Sync or Bad H_CRC): Enter **Resync Mode**.
    - **Resync Mode**:
        - Scan buffer byte-by-byte for `SYNC` word.
        - If found, attempt to parse Header.
        - If Header valid (H_CRC ok), switch to **Fast Path** to read payload.
        - If Header invalid, continue scanning.
- Buffer management:
    - `std::vector<uint8_t> _buffer` to hold incoming stream.
    - Handle partial reads (wait for more data).

### Verification

#### [NEW] [main.cpp](file:///c:/Users/cb/code/frameproto/main.cpp)
- Simulate a sender and receiver.
- Inject random noise (delete bytes, insert garbage, modify bytes) into the stream.
- Verify that valid messages are eventually recovered.

## High Performance Refactoring

### Goal
Optimize for 10Gbps throughput by eliminating memory moves and minimizing copies.

### Changes

#### [NEW] [RingBuffer.h](file:///c:/Users/cb/code/frameproto/RingBuffer.h)
- Fixed-size circular buffer (e.g., 2MB).
- Methods: `write(data, len)`, `read(len)`, `peek(offset)`, `commitRead(len)`.
- Handles wrapping logic internally.

#### [MODIFY] [FrameReceiver.h](file:///c:/Users/cb/code/frameproto/FrameReceiver.h)
- **Storage**: Replace `std::vector<uint8_t>` with `RingBuffer`.
- **Interface**: Change Callback to `std::function<void(const uint8_t* data, size_t len)>`.
    - *Note*: Since RingBuffer might wrap, we might need to linearize the payload before callback if it wraps around the edge. Or provide a `getLinear` method in RingBuffer that returns a pointer (copying only if wrapped).
- **Logic**:
    - `onDataReceived` writes to RingBuffer.
    - State machine peeks/reads from RingBuffer without `erase`.

#### [MODIFY] [FrameSender.h](file:///c:/Users/cb/code/frameproto/FrameSender.h)
- Add `struct FrameParts { FrameHeader h; const uint8_t* p; uint32_t p_len; uint32_t footer; };`
- `buildFrame` returns `FrameParts` (or similar) to allow `writev` usage.
- *Alternative*: Keep `buildFrame` for simple usage but optimize internal vector reservation. For true 10Gbps, we assume the user knows how to use `iovec`. Let's provide a helper `getFrameParts`.

#### [MODIFY] [main.cpp](file:///c:/Users/cb/code/frameproto/main.cpp)
- Update to match new API.

