#pragma once

#include "FrameDef.h"
#include "CRC.h"
#include <vector>
#include <cstdint>
#include <cstring>
#include <arpa/inet.h> // For htonl. If windows, might need winsock2.h or custom endian swap.

// Handling Endianness for cross-platform compatibility
#ifdef _WIN32
#include <winsock2.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <arpa/inet.h>
#endif

namespace FrameProto {

    class FrameSender {
    public:
        static std::vector<uint8_t> buildFrame(const std::vector<uint8_t>& payload) {
            std::vector<uint8_t> frame;
            uint32_t payloadLen = static_cast<uint32_t>(payload.size());
            
            // Total size = Header + Payload + Footer
            frame.reserve(HEADER_SIZE + payloadLen + FOOTER_SIZE);

            // 1. Header
            // Sync
            frame.push_back(SYNC_BYTE_1);
            frame.push_back(SYNC_BYTE_2);

            // Length (Big Endian)
            uint32_t lenBE = htonl(payloadLen);
            const uint8_t* lenPtr = reinterpret_cast<const uint8_t*>(&lenBE);
            frame.insert(frame.end(), lenPtr, lenPtr + 4);

            // H_CRC (CRC8 of the 4-byte Length field)
            uint8_t h_crc = crc8(lenPtr, 4);
            frame.push_back(h_crc);

            // 2. Payload
            frame.insert(frame.end(), payload.begin(), payload.end());

            // 3. Footer (CRC32 of Payload)
            uint32_t p_crc = CRC32::calculate(payload.data(), payloadLen);
            uint32_t crcBE = htonl(p_crc);
            const uint8_t* crcPtr = reinterpret_cast<const uint8_t*>(&crcBE);
            frame.insert(frame.end(), crcPtr, crcPtr + 4);

            return frame;
        }
    };

} // namespace FrameProto
