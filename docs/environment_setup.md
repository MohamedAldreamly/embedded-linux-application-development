# Embedded Linux Environment Setup

## 1. Overview

The development environment uses QEMU to emulate the NXP
i.MX 8M Plus Evaluation Kit. Applications are developed on
Windows and deployed to the ARM64 Linux target using SSH
and SCP.

## 2. System Configuration

| Component | Configuration |
|---|---|
| Host OS | Windows 10 |
| IDE | Visual Studio Code |
| Emulator | QEMU 11.1.0 |
| Machine | imx8mp-evk |
| CPU | ARM Cortex-A53 |
| Virtual CPU Cores | 2 |
| RAM | 1536 MiB |
| Virtual Storage | 16 GiB RAW disk |
| Target OS | Debian 12 |
| Architecture | ARM64 (AArch64) |
| Linux Kernel | 6.1.0-14-arm64 |
| Languages | C++, Python |

## 3. QEMU Discovery

The following commands were used to investigate QEMU
capabilities and supported machine models:

```cmd
qemu-system-aarch64 --version
qemu-system-aarch64 -machine help
qemu-system-aarch64 -help
```

## 4. QEMU Workspace

The emulation environment is maintained separately
from the application source repository.

```text
F:\ARM-Linux\NXP-iMX8MP\
├── boot/
│   ├── Image
│   ├── initrd
│   └── imx8mp-evk.dtb
├── images/
│   └── disk.raw
└── scripts/
    └── run_nxp.bat
```

## 5. Boot Components

| File | Purpose |
|---|---|
| Image | Linux kernel binary |
| initrd | Initial RAM filesystem |
| imx8mp-evk.dtb | Hardware description |
| disk.raw | Persistent virtual storage and root filesystem |

The environment uses direct kernel boot rather than
a complete physical-board bootloader sequence.

## 6. QEMU Launch Configuration

```batch
@echo off
cd /d "%~dp0.."

qemu-system-aarch64 ^
    -M imx8mp-evk ^
    -smp 2 ^
    -m 1536 ^
    -display none ^
    -serial null ^
    -serial stdio ^
    -monitor none ^
    -nic user,hostfwd=tcp:127.0.0.1:2222-:22 ^
    -kernel boot\Image ^
    -initrd boot\initrd ^
    -dtb boot\imx8mp-evk.dtb ^
    -append "root=/dev/mmcblk2p1 rw rootwait" ^
    -drive file=images\disk.raw,if=sd,bus=2,format=raw,id=mmcblk2

pause
```

### QEMU Options

| Option | Purpose |
|---|---|
| -M | Select the machine model |
| -smp | Configure virtual CPU cores |
| -m | Allocate guest RAM |
| -display none | Disable the graphical display window |
| -serial stdio | Connect a serial console to the host terminal |
| -kernel | Load the kernel image |
| -initrd | Load the initial RAM filesystem |
| -dtb | Provide the hardware description |
| -append | Supply kernel boot arguments |
| -drive | Attach virtual storage |
| -nic | Configure networking and SSH port forwarding |

## 7. Starting the Target

From Windows CMD:

```cmd
cd /d F:\ARM-Linux\NXP-iMX8MP
scripts\run_nxp.bat
```

Wait until Linux completes its boot process.

## 8. System Verification

From the Linux target:

```bash
uname -m
uname -r
free -h
lsblk
df -h /
ip -br a
systemctl is-active ssh
```

These commands verify the architecture, kernel,
memory, storage, network interfaces, and SSH service.

## 9. Development Tools

The following tools are used throughout the project:

- GCC and G++
- GNU Binutils
- GDB
- CMake
- Git
- Python
- OpenSSH

## 10. Safe Shutdown

From the Linux target:

```bash
sudo poweroff
```

Wait for QEMU to stop before closing its terminal
or modifying the virtual disk.

## 11. Emulation Limitations

QEMU provides a useful environment for embedded
Linux application development. However, not all
physical board peripherals and timing characteristics
are fully emulated.

Hardware interfaces must be verified individually
before use. Physical hardware validation remains
necessary for production applications.

## References

- [QEMU Documentation](https://www.qemu.org/docs/master/)
- [NXP i.MX8M QEMU Machine](https://www.qemu.org/docs/master/system/arm/imx8m.html)
- [Linux Kernel Documentation](https://docs.kernel.org/)