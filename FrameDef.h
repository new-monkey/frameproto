#pragma once

#include <cstdint>
#include <cstddef>

namespace FrameProto {

    // Sync word: 0xFA 0xF3
    constexpr uint16_t SYNC_WORD = 0xFAF3;
    constexpr uint8_t SYNC_BYTE_1 = 0xFA;
    constexpr uint8_t SYNC_BYTE_2 = 0xF3;

    // Header structure
    // Packed to ensure consistent layout
    #pragma pack(push, 1)
    struct FrameHeader {
        uint16_t sync;      // 0xFA 0xF3 (Big Endian in stream, but we handle bytes manually)
        uint32_t length;    // Payload length (Big Endian)
        uint8_t  h_crc;     // CRC8 of the Length field (4 bytes)
    };
    #pragma pack(pop)

    constexpr size_t HEADER_SIZE = sizeof(FrameHeader); // 2 + 4 + 1 = 7 bytes
    constexpr size_t FOOTER_SIZE = 4; // CRC32 (4 bytes)
    constexpr size_t MIN_FRAME_SIZE = HEADER_SIZE + FOOTER_SIZE;

    // Max payload size sanity check (e.g., 64MB)
    constexpr size_t MAX_PAYLOAD_SIZE = 64 * 1024 * 1024; 

} // namespace FrameProto
