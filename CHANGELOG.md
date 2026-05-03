# Changelog

All notable changes to this project are documented here.

Changes are listed from oldest (bottom) to newest (top).

This changelog reflects the development progression of the project from initial skeleton to final reliable data transfer implementation.

----
## / Final Version /

### Added

• Final README documentation

• UML sequence diagram (Mermaid)

• CHANGELOG file

### Changed

• Improved timeout handling and protocol progress detection (-w parameter)

• Refined retransmission behavior under high packet loss and delay

• Minor Makefile adjustments for correct build and testing

### Fixed

• Timing-related issues in client/server communication

• Edge cases causing occasional test instability

• Improved reliability under difficult network conditions (loss, delay, reordering)

## Known Limitations

• Single client per server instance

• Go-Back-N only

• Fixed window size

• No adaptive rate control

----


## / Sliding Window Phase /

### Added

• Go-Back-N sliding window implementation

• Support for multiple in-flight packets

• Window buffer for unacknowledged packets

### Changed

• Transition from stop-and-wait behavior to pipelined transmission

---

## / Timeout and Retransmission Phase /

### Added

• Timeout-based retransmission mechanism

• Poll-based waiting (no busy waiting)

• Retransmission of entire window on timeout

### Changed

• Introduced retransmission timeout

• Integrated timeout logic with protocol progress tracking

----
## / Acknowledgement Phase /

### Added

• DATA_CONFIRM packet type

• Acknowledgement handling on both client and server

• Duplicate and out-of-order packet handling

### Changed

• Improved correctness of data delivery using cumulative ACK logic

----

## / Basic Data Transfer Phase /

### Added

• DATA packet transmission

• END / END_CONFIRM termination handshake

• File and stdin/stdout support

### Changed

• Expanded from handshake-only to full data transfer

----

## / Packet Layer and Handshake Phase /

### Added

• Packet structure definition (header + payload)

• Packet encoding/decoding

• CRC32 checksum for data integrity

• INIT / INIT_CONFIRM handshake

### Changed

• Introduced session-based communication using session_id

----

## / Initial Version /

### Added

• Project skeleton and directory structure

• CLI argument parsing

• Client and server mode selection
