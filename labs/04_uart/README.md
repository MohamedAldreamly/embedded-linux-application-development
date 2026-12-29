# Lab 04 — UART Communication

Part of the **Embedded Linux Application Development** project.

**Author:** Mohamed Aldreamly

## Overview

This lab explores serial communication from Linux user space using the `termios` API. A single C++ application configures two connected virtual serial ports, exchanges messages in both directions, and verifies the received data.

The goal is to learn the application interface to UART-like serial ports without modifying the active system console or developing a kernel driver.

## Environment

| Item | Configuration |
| --- | --- |
| Host | Windows 11 |
| Guest | Debian 12 (ARM64) |
| Target | NXP i.MX8MP EVK, emulated in QEMU |
| Language | C++17 |
| Serial ports | `/tmp/uart0`, `/tmp/uart1` |
| Requested settings | 9600 baud, 8N1, no flow control |
| Linux API | `termios` |
| Virtual serial link | `socat` and pseudoterminals (PTYs) |
| Deployment | Automated via SSH/SCP |

## Lab Files

```text
04_uart/
├── main.cpp     # UART configuration and bidirectional tests
├── README.md    # Lab documentation
└── run.bat      # Automated build and run
```

## 1. Discover Serial Interfaces

The initial investigation inspected serial device nodes, registered drivers, active consoles, and the Device Tree:

```bash
ls -l /dev/ttymxc* /dev/ttyS* 2>/dev/null
sudo dmesg | grep -Ei 'uart|ttymxc|ttyS'
sudo cat /proc/tty/driver/serial
cat /sys/class/tty/console/active
find /sys/firmware/devicetree/base -name 'serial@*'
```

Observed configuration:

| Device / controller | Observed status |
| --- | --- |
| `/dev/ttyS0`–`/dev/ttyS3` | UART type unknown; no recognized UART behind these entries |
| `serial@30860000` | Disabled in Device Tree |
| `serial@30880000` | Disabled in Device Tree |
| `serial@30890000` / `ttymxc1` | Enabled; active serial console |
| `serial@30a60000` | Disabled in Device Tree |

The active consoles were `tty0` and `ttymxc1`. The latter was deliberately left untouched to preserve console access.

Instead of modifying the Device Tree or QEMU serial hardware configuration, the lab uses two linked pseudoterminals.

## 2. Prepare Virtual Serial Ports

Inside Debian, install the required utility if needed:

```bash
sudo apt install socat
```

Start the virtual serial link:

```bash
socat -d -d pty,raw,echo=0,link=/tmp/uart0 pty,raw,echo=0,link=/tmp/uart1
```

Keep this process running in its own terminal or SSH session.

In another SSH session, verify the links:

```bash
ls -l /tmp/uart0 /tmp/uart1
```

The links observed during the lab pointed to `/dev/pts/1` and `/dev/pts/2`. The allocated PTY numbers may change between runs.

```text
C++ endpoint fd0                              C++ endpoint fd1
        |                                             |
    /tmp/uart0 -------- socat virtual link -------- /tmp/uart1
        |                                             |
      PTY 0                                         PTY 1
```

An optional shell-level test before running the application:

```bash
timeout 5 head -n 1 /tmp/uart1 & sleep 0.2; printf 'Hello UART\n' > /tmp/uart0; wait
```

Expected output: `Hello UART`.

## 3. Linux Serial Programming Interface

| Function / option | Purpose |
| --- | --- |
| `open()` | Open a serial device and obtain its file descriptor |
| `O_RDWR` | Enable reading and writing |
| `O_NOCTTY` | Prevent the device from becoming the controlling terminal |
| `tcgetattr()` | Retrieve the port's current terminal attributes |
| `cfmakeraw()` | Disable line processing, echo and special character handling |
| `cfsetispeed()` / `cfsetospeed()` | Set the requested receive and transmit baud rates |
| `tcsetattr()` | Apply the configured attributes |
| `tcflush()` | Clear queued data before testing |
| `write()` / `read()` | Transmit and receive bytes |
| `close()` | Release the file descriptor |

The application uses `<termios.h>`, `<fcntl.h>` and `<unistd.h>`, with no external C++ serial library.

### Serial Configuration

| Setting | Value |
| --- | --- |
| Input and output baud rate | `B9600` |
| Data bits | `CS8` |
| Parity | Disabled (`PARENB` cleared) |
| Stop bits | One (`CSTOPB` cleared) |
| Receiver | Enabled (`CREAD`) |
| Modem control lines | Ignored (`CLOCAL`) |
| Hardware flow control | Disabled (`CRTSCTS` cleared) |
| Software flow control | Disabled (`IXON`, `IXOFF`, `IXANY` cleared) |
| Terminal mode | Raw |
| Minimum read count | `VMIN = 0` |
| Read timeout | `VTIME = 10` (1 second per read when no data arrives) |

The configuration flow is:

```text
open -> tcgetattr -> cfmakeraw -> configure fields -> tcsetattr
```

## 4. Application Structure

All functions are implemented inside `main.cpp`.

| Function | Responsibility |
| --- | --- |
| `configure_uart()` | Apply the serial settings and read timeout |
| `open_uart()` | Open and configure a port |
| `write_all()` | Handle partial writes until the message is fully sent |
| `read_exact()` | Accumulate the requested number of bytes or report an error / timeout |
| `test_direction()` | Send, receive and compare a test message |

UART is a byte stream, so a single read is not guaranteed to return an entire message. The test handles partial reads and writes.

The application opens both ports, flushes previous test data, verifies both directions, closes the ports, and returns a success or failure exit status.

## 5. Build and Run

Keep `socat` running, then execute from the lab directory on the Windows host:

```bat
run.bat
```

The script automates source transfer, compilation and execution on the Debian QEMU guest through SSH/SCP.

## 6. Test Results

The program tests both directions of the serial link:

1. UART0 sends a message to UART1.
2. UART1 sends a different message to UART0.
3. Each received message is compared with the exact transmitted bytes.

Expected application output:

```text
/tmp/uart0 opened (requested 9600 8N1)
/tmp/uart1 opened (requested 9600 8N1)

[UART0 -> UART1]
TX: Hello from UART0
RX: Hello from UART0
Test: PASS

[UART1 -> UART0]
TX: Hello from UART1
RX: Hello from UART1
Test: PASS

Result: PASS
```

The C++ application passed compilation with warnings enabled and both directions passed in a local Linux PTY test. The QEMU guest's port discovery and virtual-link setup were observed during the lab; its final C++ output was not captured here.

## 7. Scope and Limitations

- This lab validates Linux user-space serial operations using virtual serial ports.
- PTYs do not simulate electrical UART signaling, actual baud-rate timing, parity errors or physical flow control.
- Device Tree modification, additional hardware UART enablement and production serial drivers are deferred until needed in a real project.

## References

- Linux terminal attributes: `<termios.h>` and `man termios`.
- Pseudoterminals: `man pty`.
- Virtual serial link: `man socat`.
