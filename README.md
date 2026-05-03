# IPK project 2 - Reliable File Transfer over UDP
Reliable file transfer protocol over UDP
---

## Overview

The goal of this project was to implement a reliable file and byte-stream transfer protocol over UDP.
This application consists of a client and a server in a single executable named 'ipk-rdt'.
Since UDP does not provide reliability, ordering, or retransmissions, these features are implemented manually in user space.
The protocol design is inspired by TCP but simplified to meet assignment requirements.

---

## Features and Behavior
- Reliable data transfer over UDP
- Client and server modes
- IPv4 and IPv6 support
- File and standard input/output support
- Binary-safe transfer
- Sliding window transmission
- Retransmissions and acknowledgements
- Duplicate and out-of-order handling
- CRC32 integrity protection
- Explicit session establishment and termination
- Timeout-based failure detection (-w parameter)

---

## Usage

### Server:
```bash
./ipk-rdt -s -p PORT [-a ADDRESS] [-o OUTPUT] [-w TIMEOUT] [-h | --help]
```

### Client:
```bash
./ipk-rdt -c -a HOST -p PORT [-i INPUT] [-w TIMEOUT] [-h | --help]
```

where:

-s              run as server

-c              run as client

-a ADDRESS      address (server bind / client connect)

-p PORT         port number

-i INPUT        input file (client), default stdin

-o OUTPUT       output file (server), default stdout

-w TIMEOUT      max time without protocol progress (seconds)

-h, --help      show help


### Notes

If no input file is specified, client reads from stdin.  
If no output file is specified, server writes to stdout.


## Examples
### File transfer
```bash
./ipk-rdt -s -p 9000 -o received.bin
./ipk-rdt -c -a 127.0.0.1 -p 9000 -i sample.bin
```

### stdin to stdout
```bash
./ipk-rdt -s -p 9000
printf "IPK\n" | ./ipk-rdt -c -a 127.0.0.1 -p 9000
```

## Build
---
```bash
make
make clean
make test
```


## Implementation Notes / Design Decisions

### Protocol Design
Each UDP packet contains:

• protocol magic

• packet type

• session ID (identifies the transfer)

• segment ID

• confirmed_up_to (acknowledgement)

• payload length

• checksum (CRC32)

• payload

Maximum payload size is limited to 1024 bytes so that the total packet size (header + payload) stays below 1200 bytes of UDP payload.

---

### Packet Types

• INIT

• INIT_CONFIRM

• DATA

• DATA_CONFIRM

• END

• END_CONFIRM

---

### Session Lifecycle
1. Client sends INIT
2. Server replies INIT_CONFIRM
3. Client sends DATA packets
4. Server sends DATA_CONFIRM
5. Client sends END
6. Server sends END_CONFIRM

--- 

### Reliability Strategy
The protocol uses a sliding window with Go-Back-N.

• multiple packets in flight

• receiver expects ordered segments

• out-of-order packets are discarded

• duplicates are ignored

---

### Retransmission
• timeout-based retransmission

• entire window retransmitted

• no busy waiting (poll used)

---

### Timeout Handling (-w)
The -w parameter defines the maximum allowed time without protocol progress.

Protocol progress includes:

• receiving INIT_CONFIRM

• receiving DATA_CONFIRM

• receiving new data

• successful session termination

If no progress is observed for TIMEOUT seconds, the program terminates with a non-zero exit code.

Timeout applies to all protocol phases (INIT, DATA, END).

---

## Testing

### Testing Methodology
Tests were executed using a Bash test suite (`make test`) simulating:

- normal transfers
- packet loss
- duplication
- reordering

Example: 
Input: random binary file (5 MiB)
Expected: identical output
Result: verified using `cmp` -> identical output

The environment included macOS and Linux VM

---

Run automated tests (Bash test suite):
```bash
make test
```

Test coverage includes:

• file transfers

• stdin/stdout transfers

• empty input

• binary data

• large files (1 MiB, 5 MiB)

• IPv6

• repeated transfers

• invalid arguments

## Measured Behavior
The implementation was tested on macOS (MacBook M2 Pro) and in the reference Linux virtual machine.

All tests passed successfully in both environments.

The protocol remained stable under packet loss, duplication, and reordering conditions.

---

## Known Limitations

• single client per server

• no congestion control

• fixed window size (no dynamic adaptation)

• Go-Back-N only (no selective repeat)

• the protocol does not adapt its sending rate to network conditions

• performance degrades under extreme loss


## Possible Improvements

• Selective Repeat protocol instead of Go-Back-N

• adaptive retransmission timeout

• dynamic window size adjustment

• parallel client handling on server


## UML / Sequence Diagram

```mermaid
sequenceDiagram
    participant C as Client
    participant S as Server

    %% Session establishment
    C->>S: INIT
    S-->>C: INIT_CONFIRM

    %% Data transfer (Go-Back-N)
    C->>S: DATA seq=0
    C->>S: DATA seq=1
    C->>S: DATA seq=2

    Note over C,S: DATA seq=1 lost

    S-->>C: DATA_CONFIRM seq=0
    Note over S: seq=2 discarded (out-of-order)

    Note over C: Retransmission timeout

    C->>S: DATA seq=1 retransmit
    C->>S: DATA seq=2 retransmit

    S-->>C: DATA_CONFIRM seq=1
    S-->>C: DATA_CONFIRM seq=2

    %% Termination
    C->>S: END
    S-->>C: END_CONFIRM
```

## LLM Usage

LLM tools were used for:

• Understanding networking concepts and system libraries needed for development

• Refining implementation details

• Debugging and code review assistance

• The test suite was designed and implemented with assistance of LLM tools

The final implementation, protocol design, and testing were performed independently.


## Author

Boris Nicolas Dráb

FIT VUT Brno


## References

• RFC 793 - Transmission Control Protocol (TCP)

• CRC32 algorithm documentation: https://en.wikipedia.org/wiki/Cyclic_redundancy_check

• Go-Back-N ARQ: https://www.youtube.com/watch?v=QD3oCelHJ20

• NESFIT Gitea repository: https://git.fit.vutbr.cz/NESFIT/IPK-Examples/src/branch/main/examples/c/DemoUdp