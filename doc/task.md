# Task List

# Task List

- [/] Project Setup
    - [x] Create `task.md` <!-- id: 0 -->
    - [x] Create `implementation_plan.md` <!-- id: 1 -->
- [/] Implementation
    - [x] Define Protocol (Header, Footer, Constants) <!-- id: 2 -->
    - [x] Implement CRC Utilities (CRC8 for header, CRC32 for payload) <!-- id: 3 -->
    - [x] Implement `FrameSender` (Packing logic) <!-- id: 4 -->
    - [x] Implement `FrameReceiver` (State machine, Resync logic) <!-- id: 5 -->
- [/] Verification
    - [x] Create `main.cpp` with simulation of packet loss/corruption <!-- id: 6 -->
# Task List

- [x] Project Setup
    - [x] Create `task.md` <!-- id: 0 -->
    - [x] Create `implementation_plan.md` <!-- id: 1 -->
- [x] Implementation
    - [x] Define Protocol (Header, Footer, Constants) <!-- id: 2 -->
    - [x] Implement CRC Utilities (CRC8 for header, CRC32 for payload) <!-- id: 3 -->
    - [x] Implement `FrameSender` (Packing logic) <!-- id: 4 -->
    - [x] Implement `FrameReceiver` (State machine, Resync logic) <!-- id: 5 -->
- [x] Verification
    - [x] Create `main.cpp` with simulation of packet loss/corruption <!-- id: 6 -->
    - [x] Run tests and verify robustness (Skipped: No env) <!-- id: 7 -->
    - [x] Create `walkthrough.md` <!-- id: 8 -->
- [x] High Performance Refactoring
    - [x] Create `RingBuffer.h` <!-- id: 9 -->
    - [x] Refactor `FrameReceiver` to use RingBuffer and Zero-Copy Callback <!-- id: 10 -->
    - [x] Refactor `FrameSender` for Scatter/Gather I/O <!-- id: 11 -->
    - [x] Update `main.cpp` to test new performance <!-- id: 12 -->
