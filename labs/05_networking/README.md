# Lab 05 — TCP and UDP Networking

Part of the **Embedded Linux Application Development** project.

**Author:** Mohamed Aldreamly

## Overview

This lab explores IPv4 networking from Linux user space using the native Socket API. Two independent C++ applications operate as a server and a client; each supports TCP and UDP, selected through a command-line argument.

The goal is to understand network endpoints, connection setup, data exchange, and basic failure handling before moving to application-layer IoT protocols.

## Environment

| Item | Configuration |
| --- | --- |
| Host | Windows 11 |
| Guest | Debian 12 (ARM64) |
| Target | NXP i.MX8MP EVK, emulated in QEMU |
| Language | C++17 |
| Network interface | `end0` |
| Observed guest IPv4 | `10.0.2.15/24` |
| Observed default gateway | `10.0.2.2` |
| Server port | `5000` |
| Protocols | TCP and UDP over IPv4 |
| Deployment | Automated via SSH/SCP |

The guest IPv4 address is assigned through DHCP. The applications default to `10.0.2.15`; both also accept an optional IPv4 address argument when invoked directly.

## Lab Files

```text
05_networking/
├── server.cpp   # TCP and UDP server implementation
├── client.cpp   # TCP and UDP client implementation
├── run.bat      # Automated build and run
└── README.md    # Lab documentation
```

## 1. Network Discovery

The network configuration and listening services were inspected inside Debian:

```bash
ip -br addr
ip route
sudo ss -lntup
```

Observed IPv4 interfaces:

| Interface | State | IPv4 address |
| --- | --- | --- |
| `lo` | Loopback | `127.0.0.1/8` |
| `end0` | Up | `10.0.2.15/24` |
| `end1` | Down | None |
| `can0` | Down | None |

The default route was `default via 10.0.2.2 dev end0`. The port listing showed SSH, DNS, DHCP and LLMNR services, but no listening service on port 5000 at the time of inspection.

Both test applications run inside the Debian guest. This demonstrates the Linux networking API without exposing application ports to the Windows host or modifying QEMU port forwarding.

## 2. Architecture

```text
                 Debian / QEMU
  +-------------------------------------------+
  |                                           |
  |  Client                   Server          |
  |  10.0.2.15:<ephemeral>    10.0.2.15:5000  |
  |       |                       |           |
  |       +---- Socket API -------+           |
  |                   |                       |
  |            Linux TCP/IP stack             |
  +-------------------------------------------+
```

The server binds to a known address and port. Linux automatically selects the client's source endpoint; the server reports that endpoint on receipt or connection acceptance.

Because both applications run on the same guest, packets addressed to the guest itself can be routed locally by the kernel. Physical Ethernet communication and Windows-to-guest application traffic are outside this lab's scope.

## 3. Socket API

| Function | Purpose |
| --- | --- |
| `socket()` | Create a socket and obtain its file descriptor |
| `bind()` | Assign a local IPv4 address and port |
| `listen()` | Enable TCP connection listening |
| `accept()` | Accept one TCP connection and return a separate connected socket |
| `connect()` | Establish a TCP connection to the server |
| `send()` / `recv()` | Transfer bytes over a connected TCP socket |
| `sendto()` / `recvfrom()` | Send and receive UDP datagrams with endpoint information |
| `setsockopt()` | Configure socket options |
| `getsockname()` | Query the local endpoint selected by the kernel |
| `close()` | Release a socket descriptor |

### IPv4 Addressing

A `sockaddr_in` stores the address family, IPv4 address and port.

- `AF_INET`: IPv4 addressing.
- `htons()` / `ntohs()`: Convert 16-bit port values between host and network byte order.
- `inet_pton()`: Convert a textual IPv4 address to binary.
- `inet_ntop()`: Convert a binary IPv4 address to readable text.
- `bind()` receives the local server address.
- `connect()` receives the remote server address.
- `accept()` and `recvfrom()` can populate the peer address.
- `sendto()` receives the datagram's destination address.

## 4. TCP Communication

TCP uses `SOCK_STREAM`. The protocol establishes a connection and transfers an ordered byte stream; it does not preserve application message boundaries.

```text
Server                         Client
  socket()                       socket()
  bind()
  listen()
  accept()  <------------------  connect()
  recv()    <------------------  send()
  send()    ------------------>  recv()
  close()                        close()
```

The server uses a backlog of five pending connections. Each accepted connection has a new file descriptor, separate from the listening socket.

### Data Transfer

- `send_all()` loops until all requested bytes have been sent.
- `recv_exact()` accumulates the expected number of bytes, using `MSG_WAITALL` and checking for incomplete transfers.
- `MSG_NOSIGNAL` prevents a broken TCP connection from terminating the process through SIGPIPE.
- `EINTR` is handled by retrying interrupted send and receive operations.

The fixed messages used in this lab are 12 bytes each. A production stream protocol would require a message framing strategy.

## 5. UDP Communication

UDP uses `SOCK_DGRAM`. No connection handshake, `listen()` or `accept()` is needed for the sendto/recvfrom approach used here.

```text
Server                         Client
  socket()                       socket()
  bind()
  recvfrom() <-----------------  sendto()
  sendto()   ----------------->  recvfrom()
  close()                        close()
```

The server obtains the client's address from `recvfrom()` and uses it to send the response. The client checks both the response contents and the sender's IP address and port.

UDP preserves datagram boundaries, but does not guarantee delivery, ordering, or retransmission. The lab uses a 256-byte receive buffer and does not implement UDP retries.

## 6. Socket Options and Timeouts

| Option | Purpose |
| --- | --- |
| `SOL_SOCKET` | General socket-option level |
| `SO_REUSEADDR` | Allows appropriate reuse of the TCP server address on restart |
| `SO_RCVTIMEO` | Configures a receive timeout of five seconds |

`SO_REUSEADDR` is set on the TCP server socket before binding. It does not override another active TCP listener.

The receive timeout is configured on the TCP server's accepted socket and on both client modes. The server intentionally waits without an initial timeout for a TCP connection or UDP request.

This timeout applies to individual receive operations; it is not an overall transaction deadline or a send/connect timeout.

## 7. Build and Run

Open two Command Prompt windows in the Windows lab directory. Start the server first, followed by the client.

### TCP Test

**Terminal 1:**

```bat
run.bat server tcp
```

**Terminal 2:**

```bat
run.bat client tcp
```

### UDP Test

**Terminal 1:**

```bat
run.bat server udp
```

**Terminal 2:**

```bat
run.bat client udp
```

The script automates source transfer, compilation and execution on the Debian QEMU guest through SSH/SCP. The command-line protocol argument selects the correct implementation.

## 8. Test Results

Both protocols exchange the same request and response:

- Client to server: `Hello Server`
- Server to client: `Hello Client`

Example expected output for TCP:

```text
# Server
TCP Server listening on 10.0.2.15:5000
Client connected
Client: 10.0.2.15:<ephemeral-port>
RX: Hello Server
TX: Hello Client
TCP test: PASS

# Client
TCP connected to 10.0.2.15:5000
Local endpoint: 10.0.2.15:<ephemeral-port>
TX: Hello Server
RX: Hello Client
TCP test: PASS
```

UDP follows the same request/response pattern and reports `UDP test: PASS`.

Both programs compiled successfully with C++17, `-Wall -Wextra -Wpedantic -Werror`. TCP and UDP each passed two consecutive local Linux tests using the loopback address. The target lab setup was observed and completion was acknowledged; the exact QEMU runtime transcript is not included here.

## 9. Scope and Limitations

- Each application handles one request/response exchange per run.
- Multi-client concurrency, nonblocking sockets and event-driven I/O are deferred.
- The messages have fixed, known lengths; application framing is not implemented.
- TLS, HTTP and MQTT are subsequent topics.
- The default address must match the current guest IPv4 configuration.

## References

- [Linux Socket API — Debian 12](https://manpages.debian.org/bookworm/manpages/socket.7.en.html)
- [Linux TCP — Debian 12](https://manpages.debian.org/bookworm/manpages/tcp.7.en.html)
- [Beej's Guide to Network Programming — Client-Server Examples](https://beej.us/guide/bgnet/html/split/client-server-background.html)
