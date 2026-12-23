# Lab 03 — I2C Communication

Part of the **Embedded Linux Application Development** project.

**Author:** Mohamed Aldreamly

## Overview

This lab explores I2C communication from Linux user space. A single C++ application queries the I2C adapter, writes one byte to an emulated EEPROM, and verifies the result using two different read methods.

The goal is to understand the Linux hardware interface and basic I2C transactions, rather than implement a production EEPROM driver.

## Environment

| Item | Configuration |
| --- | --- |
| Host | Windows 11 |
| Guest | Debian 12 (ARM64) |
| Target | NXP i.MX8MP EVK, emulated in QEMU |
| Language | C++17 |
| I2C device node | `/dev/i2c-0` |
| EEPROM slave address | `0x50` (7-bit) |
| Test memory address | `0x10` (8-bit memory addressing assumed) |
| Linux interface | `i2c-dev` |
| Deployment | SSH/SCP, with compilation on the Debian guest |

## Lab Files

```text
03_i2c/
├── main.cpp     # All I2C discovery and EEPROM tests
├── README.md    # Lab documentation
├── result.txt   # Test results
└── run.bat      # Automated build and run
```

## 1. Prepare the I2C Interface

Inside the Debian guest, check the registered adapters and device nodes:

```bash
ls /sys/class/i2c-adapter/
ls -l /dev/i2c*
sudo i2cdetect -l
```

If the adapters exist in sysfs but the device nodes are missing, load the user-space interface:

```bash
sudo modprobe i2c-dev
```

Install the necessary tools if they are missing:

```bash
sudo apt install i2c-tools g++
```

The observed adapters in this QEMU setup were:

```text
i2c-0   i2c   30a20000.i2c   I2C adapter
i2c-2   i2c   30a40000.i2c   I2C adapter
```

Probe the selected emulated I2C bus:

```bash
sudo i2cdetect -y 0
```

The scan returned an acknowledgment at address `0x50`. This confirms that a device responds at that address; the EEPROM tests assume the device uses an 8-bit memory address.

> Bus scanning can affect some real devices. This command is intended for the known emulated lab bus.

## 2. Linux I2C Programming Interface

The application uses the standard Linux user-space API without an external I2C library.

| API | Purpose |
| --- | --- |
| `open()` | Open the adapter device and obtain a file descriptor |
| `ioctl(fd, I2C_FUNCS, &funcs)` | Query the adapter functionality bitmask |
| `ioctl(fd, I2C_SLAVE, address)` | Select the slave for ordinary reads and writes |
| `write()` | Send bytes to the selected slave |
| `read()` | Receive bytes from the selected slave |
| `ioctl(fd, I2C_RDWR, &transfer)` | Execute a group of I2C messages as a combined transfer |
| `close()` | Release the adapter file descriptor |

The relevant headers are `<linux/i2c.h>`, `<linux/i2c-dev.h>`, `<sys/ioctl.h>`, `<fcntl.h>` and `<unistd.h>`.

### Application Execution Flow

```text
C++ application
    |
    v
Linux i2c-dev interface
    |
    v
Linux I2C subsystem
    |
    v
i2c_imx adapter driver
    |
    v
Emulated I2C controller and EEPROM
```

## 3. Application Structure

All functions are implemented in `main.cpp`.

| Function | Responsibility |
| --- | --- |
| `discover_adapter()` | Print I2C/SMBus capabilities and check raw I2C support |
| `select_slave()` | Select the EEPROM slave address |
| `write_eeprom()` | Write one data byte to a memory address |
| `read_eeprom_basic()` | Read with separate write and read transactions |
| `read_eeprom_combined()` | Read using a combined transaction and Repeated Start |
| `test_eeprom()` | Compare the two read results with the written value |
| `check_count()` | Detect errors and incomplete transfers |

The program opens the adapter once, performs discovery and testing, releases the file descriptor, and returns an exit status indicating success or failure.

## 4. I2C Transactions

### EEPROM Write

The write buffer contains the memory address followed by the data byte. The slave address is selected separately through `I2C_SLAVE`.

Example: write `0xCD` to memory address `0x10`.

```text
START | 0x50 + W | ACK | 0x10 | ACK | 0xCD | ACK | STOP
```

The current application waits 10 ms after writing to allow the EEPROM write cycle to complete.

### Basic Read

The write operation sets the EEPROM memory pointer. A separate read operation retrieves the byte.

```text
START | 0x50 + W | ACK | 0x10 | ACK | STOP
START | 0x50 + R | ACK | DATA | NACK | STOP
```

### Combined Read

The application prepares two `i2c_msg` structures and submits them using `I2C_RDWR`. The second message starts without an intervening STOP.

```text
START | 0x50 + W | ACK | 0x10 | ACK | REPEATED START
      | 0x50 + R | ACK | DATA | NACK | STOP
```

| Field | Purpose |
| --- | --- |
| `addr` | Slave address |
| `flags` | Transaction options: `0` for ordinary write; `I2C_M_RD` for read |
| `len` | Number of data bytes in this message |
| `buf` | Pointer to the source or destination buffer |
| `transfer.msgs` | Pointer to the message array |
| `transfer.nmsgs` | Number of messages, not the number of bytes |

A successful basic `read()` or `write()` returns the number of bytes transferred. For `I2C_RDWR`, the result is the number of messages completed.

## 5. Build and Run

From the lab directory on the Windows host:

```bat
run.bat
```

The script automates source transfer, compilation and execution on the Debian QEMU guest through SSH/SCP.

## 6. EEPROM Test and Verification

The test reads the existing value first. It writes `0xCD` unless that byte is already `0xCD`, in which case it writes `0xAB`. This guarantees an actual change if the write succeeds.

The basic and combined reads must both return the new value.

Example expected output (when the previous value is `0xAB`):

```text
[EEPROM test]
Slave address:  0x50
Memory address: 0x10
Before write:   0xAB
Writing:        0xCD
Basic read:     0xCD
Combined read:  0xCD
Basic test:     PASS
Combined test:  PASS
Expected for manual verification: 0xCD

Result: PASS
```

Verify the contents independently from the Debian shell, without rerunning the application first:

```bash
sudo i2ctransfer -y 0 w1@0x50 0x10 r1
```

Expected output for the example above:

```text
0xcd
```

Compare the actual result with the value reported under **Expected for manual verification**. Running the application again changes the test value.

### Verification Status

- The I2C device nodes, adapter listing and a responding device at address `0x50` were observed inside QEMU.
- The C++ application passed compilation with warnings enabled in a Linux build environment.
- The C++ runtime output and independent shell read shown above are expected results; the final QEMU runtime log was not captured in this document.

## 7. Scope and Limitations

- This lab intentionally modifies a single EEPROM byte and leaves it changed for verification.
- The implementation assumes an 8-bit memory address and the selected emulated device.
- Multi-byte transfers, page writes, ACK polling, reusable C++ drivers and more advanced error handling are deferred until needed in a real project.
- Persistence across QEMU restarts is not tested in this lab.

## References

- Linux I2C user-space and message definitions: `/usr/include/linux/i2c-dev.h` and `/usr/include/linux/i2c.h`.
- Local command documentation: `man i2cdetect` and `man i2ctransfer`.
