#pragma once

#include "FrameDef.h"
#include "CRC.h"
#include <vector>
#include <cstdint>
#include <cstring>

// Handling Endianness
#ifdef _WIN32
#include <winsock2.h>
#else
#include <arpa/inet.h>
#endif

namespace FrameProto {

    // Structure to hold frame parts for scatter/gather I/O (writev)
    struct FrameParts {
        FrameHeader header;
        const uint8_t* payloadPtr;
        uint32_t payloadLen;
        uint32_t footerCRC; // Stored in Big Endian
    };

    class FrameSender {
    public:
        // Legacy method (copies to single vector) - kept for compatibility/ease of use
        static std::vector<uint8_t> buildFrame(const std::vector<uint8_t>& payload) {
            FrameParts parts = prepareFrame(payload.data(), payload.size());
            
            std::vector<uint8_t> frame;
            frame.reserve(HEADER_SIZE + parts.payloadLen + FOOTER_SIZE);

            // Header
            const uint8_t* hPtr = reinterpret_cast<const uint8_t*>(&parts.header);
            frame.insert(frame.end(), hPtr, hPtr + HEADER_SIZE);

            // Payload
            frame.insert(frame.end(), parts.payloadPtr, parts.payloadPtr + parts.payloadLen);

            // Footer
            const uint8_t* fPtr = reinterpret_cast<const uint8_t*>(&parts.footerCRC);
            frame.insert(frame.end(), fPtr, fPtr + FOOTER_SIZE);

            return frame;
        }

        // Zero-Copy preparation. Returns parts that can be sent via writev.
        // Note: The payload pointer must remain valid until sent.
        static FrameParts prepareFrame(const uint8_t* payload, size_t len) {
            FrameParts parts;
            
            // 1. Header
            parts.header.sync = htons(SYNC_WORD); // 0xFA 0xF3
            parts.header.length = htonl(static_cast<uint32_t>(len));
            parts.header.h_crc = crc8(reinterpret_cast<uint8_t*>(&parts.header.length), 4);

            // 2. Payload
            parts.payloadPtr = payload;
            parts.payloadLen = static_cast<uint32_t>(len);

            // 3. Footer
            uint32_t p_crc = CRC32::calculate(payload, len);
            parts.footerCRC = htonl(p_crc);

            return parts;
        }
    };

} // namespace FrameProto
