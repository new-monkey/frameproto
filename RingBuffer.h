#pragma once

#include <vector>
#include <cstdint>
#include <cstring>
#include <algorithm>

namespace FrameProto {

    class RingBuffer {
    public:
        explicit RingBuffer(size_t capacity) : _capacity(capacity), _readPos(0), _writePos(0), _count(0) {
            _buffer.resize(capacity);
            // Temp buffer for linearizing wrapped data
            _tempBuffer.resize(capacity); 
        }

        size_t size() const { return _count; }
        size_t capacity() const { return _capacity; }
        size_t available() const { return _capacity - _count; }

        // Write data into the ring buffer
        bool write(const uint8_t* data, size_t len) {
            if (len > available()) return false;

            size_t firstChunk = std::min(len, _capacity - _writePos);
            std::memcpy(&_buffer[_writePos], data, firstChunk);
            
            if (len > firstChunk) {
                std::memcpy(&_buffer[0], data + firstChunk, len - firstChunk);
            }

            _writePos = (_writePos + len) % _capacity;
            _count += len;
            return true;
        }

        // Peek at a byte at offset from read head (without consuming)
        uint8_t peek(size_t offset) const {
            if (offset >= _count) return 0; // Should check bounds before calling
            return _buffer[(_readPos + offset) % _capacity];
        }

        // Peek multiple bytes (copy to out)
        void peekBytes(size_t offset, uint8_t* out, size_t len) const {
            if (offset + len > _count) return; // Error

            size_t start = (_readPos + offset) % _capacity;
            size_t firstChunk = std::min(len, _capacity - start);
            std::memcpy(out, &_buffer[start], firstChunk);
            
            if (len > firstChunk) {
                std::memcpy(out + firstChunk, &_buffer[0], len - firstChunk);
            }
        }

        // Get a pointer to linear data of length 'len'.
        // If data wraps, it copies to a temp buffer and returns that.
        // Otherwise returns pointer into ring buffer.
        const uint8_t* getLinearReadable(size_t len) {
            if (len > _count) return nullptr;

            if (_readPos + len <= _capacity) {
                // Contiguous
                return &_buffer[_readPos];
            } else {
                // Wrapped, copy to temp
                size_t firstChunk = _capacity - _readPos;
                std::memcpy(&_tempBuffer[0], &_buffer[_readPos], firstChunk);
                std::memcpy(&_tempBuffer[firstChunk], &_buffer[0], len - firstChunk);
                return &_tempBuffer[0];
            }
        }

        // Advance read head (consume data)
        void commitRead(size_t len) {
            if (len > _count) len = _count;
            _readPos = (_readPos + len) % _capacity;
            _count -= len;
        }

    private:
        std::vector<uint8_t> _buffer;
        std::vector<uint8_t> _tempBuffer; // For linearization
        size_t _capacity;
        size_t _readPos;
        size_t _writePos;
        size_t _count;
    };

} // namespace FrameProto
