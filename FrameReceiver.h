#pragma once

#include "FrameDef.h"
#include "CRC.h"
#include <vector>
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
        using Callback = std::function<void(const std::vector<uint8_t>&)>;

        FrameReceiver(Callback cb) : _callback(cb), _state(State::FAST_PATH_SYNC) {}

        void onDataReceived(const uint8_t* data, size_t len) {
            _buffer.insert(_buffer.end(), data, data + len);
            processBuffer();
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
        std::vector<uint8_t> _buffer;
        uint32_t _currentPayloadLen = 0;

        void processBuffer() {
            bool progress = true;
            while (progress) {
                progress = false;
                switch (_state) {
                    case State::FAST_PATH_SYNC:
                        // Expect SYNC at the beginning
                        if (_buffer.size() >= 2) {
                            if (_buffer[0] == SYNC_BYTE_1 && _buffer[1] == SYNC_BYTE_2) {
                                _state = State::FAST_PATH_HEADER;
                                progress = true;
                            } else {
                                // Fast path failed, switch to Resync
                                _state = State::RESYNC_SEARCH;
                                progress = true; 
                            }
                        }
                        break;

                    case State::FAST_PATH_HEADER:
                        // Need HEADER_SIZE (7 bytes)
                        if (_buffer.size() >= HEADER_SIZE) {
                            // We already checked SYNC in previous state, but let's re-verify if we want to be safe,
                            // or just assume it's there. 
                            // Actually, if we came from FAST_PATH_SYNC, 0 and 1 are SYNC.
                            
                            // Parse Length
                            uint32_t lenBE;
                            std::memcpy(&lenBE, &_buffer[2], 4);
                            // Verify H_CRC
                            uint8_t stored_crc = _buffer[6];
                            uint8_t calc_crc = crc8(reinterpret_cast<uint8_t*>(&lenBE), 4);

                            if (stored_crc == calc_crc) {
                                _currentPayloadLen = ntohl(lenBE);
                                if (_currentPayloadLen > MAX_PAYLOAD_SIZE) {
                                    // Sanity check failed
                                    _state = State::RESYNC_SEARCH;
                                    // Consume 1 byte to start search
                                    _buffer.erase(_buffer.begin()); 
                                    progress = true;
                                } else {
                                    _state = State::FAST_PATH_PAYLOAD;
                                    progress = true;
                                }
                            } else {
                                // Header CRC failed
                                _state = State::RESYNC_SEARCH;
                                // Consume 1 byte to start search
                                _buffer.erase(_buffer.begin());
                                progress = true;
                            }
                        }
                        break;

                    case State::FAST_PATH_PAYLOAD:
                        // Need HEADER_SIZE + Payload + FOOTER_SIZE
                        if (_buffer.size() >= HEADER_SIZE + _currentPayloadLen + FOOTER_SIZE) {
                            const uint8_t* payloadPtr = _buffer.data() + HEADER_SIZE;
                            const uint8_t* footerPtr = payloadPtr + _currentPayloadLen;

                            // Verify P_CRC
                            uint32_t stored_pcrc;
                            std::memcpy(&stored_pcrc, footerPtr, 4);
                            stored_pcrc = ntohl(stored_pcrc);

                            uint32_t calc_pcrc = CRC32::calculate(payloadPtr, _currentPayloadLen);

                            if (stored_pcrc == calc_pcrc) {
                                // Valid Frame
                                std::vector<uint8_t> msg(payloadPtr, payloadPtr + _currentPayloadLen);
                                _callback(msg);

                                // Consume frame
                                _buffer.erase(_buffer.begin(), _buffer.begin() + HEADER_SIZE + _currentPayloadLen + FOOTER_SIZE);
                                
                                // Stay in Fast Path
                                _state = State::FAST_PATH_SYNC;
                                progress = true;
                            } else {
                                // Payload CRC failed. Frame corrupted.
                                // Switch to Resync.
                                _state = State::RESYNC_SEARCH;
                                // Consume 1 byte to start search from next position
                                _buffer.erase(_buffer.begin());
                                progress = true;
                            }
                        }
                        break;

                    case State::RESYNC_SEARCH:
                        // Scan for SYNC
                        if (_buffer.size() >= 2) {
                            size_t foundPos = 0;
                            bool found = false;
                            for (size_t i = 0; i < _buffer.size() - 1; ++i) {
                                if (_buffer[i] == SYNC_BYTE_1 && _buffer[i+1] == SYNC_BYTE_2) {
                                    // Potential sync found
                                    // Try to verify header if we have enough bytes
                                    if (_buffer.size() - i >= HEADER_SIZE) {
                                        uint32_t lenBE;
                                        std::memcpy(&lenBE, &_buffer[i+2], 4);
                                        uint8_t stored_crc = _buffer[i+6];
                                        uint8_t calc_crc = crc8(reinterpret_cast<uint8_t*>(&lenBE), 4);
                                        
                                        if (stored_crc == calc_crc) {
                                            uint32_t len = ntohl(lenBE);
                                            if (len <= MAX_PAYLOAD_SIZE) {
                                                // Header looks valid.
                                                found = true;
                                                foundPos = i;
                                                break;
                                            }
                                        }
                                    } else {
                                        // Not enough bytes to verify header yet, but we found a sync candidate.
                                        // We should probably wait for more data or assume this is it.
                                        // To be safe, let's just consume up to i and switch to FAST_PATH_HEADER logic
                                        // which will wait for more data.
                                        found = true;
                                        foundPos = i;
                                        break;
                                    }
                                }
                            }

                            if (found) {
                                // Discard garbage before sync
                                if (foundPos > 0) {
                                    _buffer.erase(_buffer.begin(), _buffer.begin() + foundPos);
                                }
                                _state = State::FAST_PATH_HEADER;
                                progress = true;
                            } else {
                                // No sync found in current buffer.
                                // Keep the last byte just in case it's the first byte of a sync
                                if (_buffer.size() > 1) {
                                    _buffer.erase(_buffer.begin(), _buffer.end() - 1);
                                }
                            }
                        }
                        break;
                }
            }
        }
    };

} // namespace FrameProto
