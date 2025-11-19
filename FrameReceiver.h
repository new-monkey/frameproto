#pragma once

#include "FrameDef.h"
#include "CRC.h"
#include "RingBuffer.h"
#include <functional>
#include <cstdint>
#include <cstring>
#include <algorithm>

// Endianness
#ifdef _WIN32
#include <winsock2.h>
#else
#include <arpa/inet.h>
#endif

namespace FrameProto {

    class FrameReceiver {
    public:
        // Zero-copy callback: provides a pointer and length.
        // The data is valid only during the callback.
        using Callback = std::function<void(const uint8_t* data, size_t len)>;

        // Initialize with a large enough buffer (e.g., 2MB or more for 10Gbps)
        FrameReceiver(Callback cb, size_t bufferSize = 2 * 1024 * 1024) 
            : _callback(cb), _state(State::FAST_PATH_SYNC), _buffer(bufferSize) {}

        void onDataReceived(const uint8_t* data, size_t len) {
            if (!_buffer.write(data, len)) {
                // Buffer overflow! 
                // In a real high-perf scenario, we might drop connection or log error.
                // For now, we just drop the data or could try to process what we have.
                // Let's try to process first to free space.
                processBuffer();
                if (!_buffer.write(data, len)) {
                    // Still full, drop.
                }
            } else {
                processBuffer();
            }
        }

    private:
        enum class State {
            FAST_PATH_SYNC,
            FAST_PATH_HEADER,
            FAST_PATH_PAYLOAD,
            RESYNC_SEARCH
        };

        Callback _callback;
        State _state;
        RingBuffer _buffer;
        uint32_t _currentPayloadLen = 0;

        void processBuffer() {
            bool progress = true;
            while (progress) {
                progress = false;
                switch (_state) {
                    case State::FAST_PATH_SYNC:
                        // Expect SYNC at the beginning
                        if (_buffer.size() >= 2) {
                            if (_buffer.peek(0) == SYNC_BYTE_1 && _buffer.peek(1) == SYNC_BYTE_2) {
                                _state = State::FAST_PATH_HEADER;
                                progress = true;
                            } else {
                                _state = State::RESYNC_SEARCH;
                                progress = true; 
                            }
                        }
                        break;

                    case State::FAST_PATH_HEADER:
                        // Need HEADER_SIZE (7 bytes)
                        if (_buffer.size() >= HEADER_SIZE) {
                            // Read Length (bytes 2-5)
                            uint32_t lenBE;
                            _buffer.peekBytes(2, reinterpret_cast<uint8_t*>(&lenBE), 4);
                            
                            // Read H_CRC (byte 6)
                            uint8_t stored_crc = _buffer.peek(6);
                            uint8_t calc_crc = crc8(reinterpret_cast<uint8_t*>(&lenBE), 4);

                            if (stored_crc == calc_crc) {
                                _currentPayloadLen = ntohl(lenBE);
                                if (_currentPayloadLen > MAX_PAYLOAD_SIZE) {
                                    _state = State::RESYNC_SEARCH;
                                    _buffer.commitRead(1); // Consume 1 byte
                                    progress = true;
                                } else {
                                    _state = State::FAST_PATH_PAYLOAD;
                                    progress = true;
                                }
                            } else {
                                _state = State::RESYNC_SEARCH;
                                _buffer.commitRead(1); // Consume 1 byte
                                progress = true;
                            }
                        }
                        break;

                    case State::FAST_PATH_PAYLOAD:
                        // Need HEADER_SIZE + Payload + FOOTER_SIZE
                        if (_buffer.size() >= HEADER_SIZE + _currentPayloadLen + FOOTER_SIZE) {
                            // Get linear view of the payload for CRC calculation and callback
                            // We need to access payload + footer.
                            // Payload starts at offset HEADER_SIZE.
                            
                            // To avoid copying payload for CRC, we can use a chunked CRC if RingBuffer exposed it,
                            // but for now let's use getLinearReadable which might copy if wrapped.
                            // Optimization: Check if wrapped. If not, zero copy.
                            
                            // We need the whole frame (Header+Payload+Footer) to be consumed eventually.
                            // But we only need Payload+Footer for verification.
                            
                            // Let's get the payload pointer first.
                            // Note: getLinearReadable starts from readPos.
                            // We need to skip HEADER_SIZE to get to payload.
                            // But getLinearReadable is from readPos.
                            
                            // Strategy:
                            // 1. Peek Footer CRC.
                            // 2. Calculate Payload CRC.
                            
                            uint32_t stored_pcrc;
                            _buffer.peekBytes(HEADER_SIZE + _currentPayloadLen, reinterpret_cast<uint8_t*>(&stored_pcrc), 4);
                            stored_pcrc = ntohl(stored_pcrc);

                            // Calculate CRC. This is the expensive part if we force linearization.
                            // Ideally CRC32 should support scatter/gather or iterator.
                            // For this implementation, we will use getLinearReadable on the whole frame 
                            // (or just payload if we advance read pointer temporarily? No, that's messy).
                            
                            // Let's use a helper to get payload data.
                            // Since we are in "High Performance", we should avoid the copy if possible.
                            // But our CRC32 takes a pointer.
                            // Let's just use getLinearReadable for the payload part.
                            // We can't easily "peek" linear pointer at offset without exposing internal buffer.
                            // RingBuffer::getLinearReadable works at readPos.
                            
                            // Hack: We know we are at the start of the frame.
                            // We can get linear view of the WHOLE frame (Header+Payload+Footer).
                            const uint8_t* framePtr = _buffer.getLinearReadable(HEADER_SIZE + _currentPayloadLen + FOOTER_SIZE);
                            
                            const uint8_t* payloadPtr = framePtr + HEADER_SIZE;
                            
                            uint32_t calc_pcrc = CRC32::calculate(payloadPtr, _currentPayloadLen);

                            if (stored_pcrc == calc_pcrc) {
                                // Valid Frame
                                _callback(payloadPtr, _currentPayloadLen);

                                // Consume frame
                                _buffer.commitRead(HEADER_SIZE + _currentPayloadLen + FOOTER_SIZE);
                                
                                _state = State::FAST_PATH_SYNC;
                                progress = true;
                            } else {
                                // CRC failed
                                _state = State::RESYNC_SEARCH;
                                _buffer.commitRead(1);
                                progress = true;
                            }
                        }
                        break;

                    case State::RESYNC_SEARCH:
                        // Scan for SYNC
                        if (_buffer.size() >= 2) {
                            // We need to find SYNC.
                            // Linear scanning in RingBuffer is tricky if we don't have direct access.
                            // But we can peek.
                            // Optimization: getLinearReadable for as much as possible and scan with memchr/loop.
                            
                            const uint8_t* ptr = _buffer.getLinearReadable(_buffer.size());
                            // Note: this might copy if wrapped. But Resync is "slow path" so acceptable.
                            
                            size_t searchLimit = _buffer.size() - 1;
                            bool found = false;
                            size_t foundOffset = 0;

                            for (size_t i = 0; i < searchLimit; ++i) {
                                if (ptr[i] == SYNC_BYTE_1 && ptr[i+1] == SYNC_BYTE_2) {
                                    // Found candidate
                                    found = true;
                                    foundOffset = i;
                                    break;
                                }
                            }

                            if (found) {
                                _buffer.commitRead(foundOffset);
                                _state = State::FAST_PATH_HEADER;
                                progress = true;
                            } else {
                                // Consume all but last byte
                                _buffer.commitRead(searchLimit);
                            }
                        }
                        break;
                }
            }
        }
    };

} // namespace FrameProto
