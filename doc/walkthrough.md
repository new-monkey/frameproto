# Robust Framing Protocol Walkthrough

## Overview
We have implemented a robust framing protocol in C++11 designed to transport application messages over a potentially unreliable TCP stream (where bytes might be lost or corrupted).

**High Performance Version**: The current implementation is optimized for 10Gbps throughput using Ring Buffers and Zero-Copy techniques.

## Components

### 1. Protocol Definition ([FrameDef.h](file:///c:/Users/cb/code/frameproto/FrameDef.h))
- **Sync Word**: `0xFA 0xF3` (2 bytes) to identify frame start.
- **Header**: Sync + Length (4 bytes) + Header CRC8 (1 byte).
- **Footer**: Payload CRC32 (4 bytes).
- **Total Overhead**: 11 bytes per frame.

### 2. Ring Buffer ([RingBuffer.h](file:///c:/Users/cb/code/frameproto/RingBuffer.h))
- **Purpose**: Eliminates $O(N)$ memory moves associated with `std::vector::erase`.
- **Mechanism**: Fixed-size circular buffer. Reads and writes just advance pointers.
- **Zero-Copy Linearization**: Provides a [getLinearReadable](file:///c:/Users/cb/code/frameproto/RingBuffer.h#57-74) method that returns a direct pointer to data if contiguous, or copies to a temp buffer *only* if the data wraps around the ring edge.

### 3. Frame Sender ([FrameSender.h](file:///c:/Users/cb/code/frameproto/FrameSender.h))
- **Scatter/Gather Support**: [prepareFrame](file:///c:/Users/cb/code/frameproto/FrameSender.h#49-69) returns a [FrameParts](file:///c:/Users/cb/code/frameproto/FrameSender.h#19-25) structure containing pointers to header, payload, and footer.
- **Zero-Copy Sending**: Allows using `writev` (or similar OS calls) to send the frame parts without assembling them into a single contiguous buffer.
- **Legacy Support**: [buildFrame](file:///c:/Users/cb/code/frameproto/FrameSender.h#28-48) is retained for simple use cases.

### 4. Frame Receiver ([FrameReceiver.h](file:///c:/Users/cb/code/frameproto/FrameReceiver.h))
- **Zero-Copy Callback**: `using Callback = std::function<void(const uint8_t* data, size_t len)>`. Passes a view of the data instead of a copy.
- **Ring Buffer Storage**: Uses [RingBuffer](file:///c:/Users/cb/code/frameproto/RingBuffer.h#10-90) to store incoming stream data.
- **State Machine**:
    - **Fast Path**: Optimistically assumes the stream is healthy.
    - **Resync Mode**: Scans for Sync word byte-by-byte without memory moves.

## Performance Optimization Summary

| Feature | Original Version | High Performance Version |
| :--- | :--- | :--- |
| **Buffer Management** | `std::vector` with `erase` ($O(N)$ moves) | [RingBuffer](file:///c:/Users/cb/code/frameproto/RingBuffer.h#10-90) (Pointer arithmetic) |
| **Receiver Callback** | `std::vector` copy | `const uint8_t*` Zero-Copy View |
| **Sender** | `std::vector` allocation + copy | [FrameParts](file:///c:/Users/cb/code/frameproto/FrameSender.h#19-25) for Scatter/Gather |
| **Throughput Target** | < 1 Gbps | ~10 Gbps (CPU bound by CRC) |

## Usage Example

```cpp
#include "FrameSender.h"
#include "FrameReceiver.h"

// Receiver (Zero-Copy)
FrameProto::FrameReceiver receiver([](const uint8_t* data, size_t len) {
    // Process data immediately. Data is valid only in this scope.
    // If needed later, copy it here.
    process_message(data, len);
});

// On new data from network
receiver.onDataReceived(buffer, length);
```
