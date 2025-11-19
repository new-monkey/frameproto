#include "FrameSender.h"
#include "FrameReceiver.h"
#include <iostream>
#include <string>
#include <random>
#include <algorithm>
#include <iomanip>

using namespace FrameProto;

// Helper to print bytes
void printHex(const std::vector<uint8_t>& data) {
    for (auto b : data) {
        std::cout << std::hex << std::setw(2) << std::setfill('0') << (int)b << " ";
    }
    std::cout << std::dec << std::endl;
}

int main() {
    std::cout << "Starting Robust Framing Protocol Test..." << std::endl;

    // 1. Generate Messages
    const int NUM_MESSAGES = 100;
    std::vector<std::vector<uint8_t>> originalMessages;
    std::vector<uint8_t> stream;

    std::mt19937 rng(42); // Fixed seed for reproducibility
    std::uniform_int_distribution<int> lenDist(10, 100);
    std::uniform_int_distribution<int> byteDist(0, 255);

    for (int i = 0; i < NUM_MESSAGES; ++i) {
        int len = lenDist(rng);
        std::vector<uint8_t> msg;
        // Add sequence number to payload for tracking
        std::string seqStr = "MSG_" + std::to_string(i) + "_";
        msg.insert(msg.end(), seqStr.begin(), seqStr.end());
        
        for (int j = 0; j < len; ++j) {
            msg.push_back(byteDist(rng));
        }
        originalMessages.push_back(msg);

        // Pack into stream
        std::vector<uint8_t> frame = FrameSender::buildFrame(msg);
        stream.insert(stream.end(), frame.begin(), frame.end());
    }

    std::cout << "Generated " << NUM_MESSAGES << " messages. Total stream size: " << stream.size() << " bytes." << std::endl;

    // 2. Corrupt the stream
    // We will corrupt the middle part of the stream to simulate a burst error
    // Let's say we corrupt 5% of the stream in chunks
    std::vector<uint8_t> corruptedStream = stream;
    
    // Delete a chunk
    int deleteStart = stream.size() / 3;
    int deleteLen = 500; // Delete 500 bytes
    corruptedStream.erase(corruptedStream.begin() + deleteStart, corruptedStream.begin() + deleteStart + deleteLen);
    std::cout << "Corrupted: Deleted " << deleteLen << " bytes at index " << deleteStart << std::endl;

    // Insert garbage
    int insertStart = stream.size() / 2;
    std::vector<uint8_t> garbage(200);
    for(auto& b : garbage) b = byteDist(rng);
    corruptedStream.insert(corruptedStream.begin() + insertStart, garbage.begin(), garbage.end());
    std::cout << "Corrupted: Inserted 200 garbage bytes at index " << insertStart << std::endl;

    // Modify random bytes
    int modifyCount = 50;
    for (int i = 0; i < modifyCount; ++i) {
        int idx = rng() % corruptedStream.size();
        corruptedStream[idx] = byteDist(rng);
    }
    std::cout << "Corrupted: Modified " << modifyCount << " random bytes." << std::endl;

    // 3. Receive
    int receivedCount = 0;
    std::vector<std::string> receivedSeqs;

    FrameReceiver receiver([&](const std::vector<uint8_t>& msg) {
        receivedCount++;
        // Extract sequence string
        std::string s(msg.begin(), msg.end());
        size_t found = s.find("MSG_");
        if (found != std::string::npos) {
            size_t end = s.find("_", found + 4);
            if (end != std::string::npos) {
                std::string seq = s.substr(found, end - found + 1);
                receivedSeqs.push_back(seq);
            }
        }
    });

    // Feed data in small chunks to simulate TCP stream
    size_t chunkSize = 64;
    for (size_t i = 0; i < corruptedStream.size(); i += chunkSize) {
        size_t len = std::min(chunkSize, corruptedStream.size() - i);
        receiver.onDataReceived(&corruptedStream[i], len);
    }

    std::cout << "Received " << receivedCount << " valid messages." << std::endl;
    
    // Verify which messages survived
    // We expect messages around the corruption points to be lost, but others to be recovered.
    
    if (receivedCount > 0 && receivedCount < NUM_MESSAGES) {
        std::cout << "SUCCESS: Protocol recovered valid messages after corruption." << std::endl;
        // Print first and last received to show recovery
        if (!receivedSeqs.empty()) {
            std::cout << "First received: " << receivedSeqs.front() << std::endl;
            std::cout << "Last received: " << receivedSeqs.back() << std::endl;
        }
    } else if (receivedCount == NUM_MESSAGES) {
        std::cout << "WARNING: All messages received? Corruption might have been too weak or lucky." << std::endl;
    } else {
        std::cout << "FAILURE: No messages received." << std::endl;
    }

    return 0;
}
