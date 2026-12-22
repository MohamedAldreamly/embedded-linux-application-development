# Lab 02 — GPIO Interfacing

Embedded Linux application development using C++ and libgpiod on an emulated NXP i.MX8MP EVK.

## Overview

This lab explores the Linux GPIO character device interface from userspace. Three C++ applications cover GPIO controller discovery, line inspection, digital input and output, and edge-event monitoring.

The source code is developed on Windows in VS Code, transferred using SCP, and compiled and executed on the ARM64 Linux target using SSH. QEMU's testing interfaces are used to inject an external virtual GPIO signal and validate event detection without physical hardware.

## Development Environment

| Component | Configuration |
| --- | --- |
| Host | Windows, VS Code |
| Target | NXP i.MX8MP EVK (QEMU) |
| Architecture | ARM64 (AArch64) |
| OS | Debian 12 |
| Linux kernel | 6.1.0-14-arm64 |
| Language | C++17 |
| GPIO library | libgpiod 1.6.3 (v1 C++ API) |
| Build and deployment | g++, SSH and SCP |
| Test tools | Python 3, QEMU QMP and QTest |

> This lab uses the libgpiod **v1 API**. The newer v2 C++ API uses different request and configuration interfaces and its examples are not directly interchangeable with this code.

## Project Structure

```text
02_gpio/
├── src/
│   ├── 01_chip_discovery.cpp
│   ├── 02_line_discovery.cpp
│   └── 03_gpio_control.cpp
├── tools/
│   ├── qmp_inspect.py
│   └── gpio_signal.py
├── results/
│   ├── 01_chip_discovery.txt
│   ├── 02_line_discovery.txt
│   └── 03_gpio_control.txt
├── run.bat
└── README.md
```

## GPIO Software Architecture

```mermaid
flowchart TD
    A["C++ application (userspace)"] --> B["libgpiod C++ bindings"]
    B --> C["libgpiod C library"]
    C -->|"ioctl / file descriptors"| D["GPIO character device: /dev/gpiochip0"]
    D --> E["Linux GPIO subsystem and controller driver"]
    E --> F["QEMU i.MX GPIO controller"]
```

The application interacts with GPIO through a userspace API rather than accessing hardware registers directly. The kernel mediates requests, configuration, resource ownership and events.

A GPIO **line offset** is a zero-based index within a GPIO controller; it is not necessarily a physical connector pin number or a hardware register address.

## Applications

| Application | Purpose | Main APIs |
| --- | --- | --- |
| `01_chip_discovery.cpp` | Enumerate GPIO controllers and count their lines | `make_chip_iter()`, `name()`, `label()`, `num_lines()` |
| `02_line_discovery.cpp` | Inspect GPIO line metadata and configuration | `line_iter`, `offset()`, `name()`, `consumer()`, `is_used()`, `direction()`, `active_state()` |
| `03_gpio_control.cpp` | Configure digital input/output and monitor edge events | `get_lines()`, `line_request`, `request()`, `set_value()`, `get_value()`, `event_wait()`, `event_read()`, `release()` |

### GPIO Configuration

The control application uses three lines on `gpiochip0`.

| Line offset | Consumer | Function |
| --- | --- | --- |
| 5 | `gpio-output-lab` | Digital output |
| 6 | `gpio-input-lab` | Digital input |
| 7 | `gpio-event-lab` | Input with rising and falling edge detection |

The lines are collected with `chip.get_lines({5, 6, 7})`. Each line is requested separately because the three functions require distinct configurations.

A `gpiod::line_request` contains a consumer label, a request type and a set of optional configuration flags. The consumer label is visible in GPIO diagnostics while the line is claimed.

The event loop performs ten wait attempts of up to one second each. An event may end an individual wait early; these are ten attempts, not necessarily ten seconds or ten events.

## Build and Run

On the Linux target, the development prerequisites are:

```bash
sudo apt install g++ gpiod libgpiod-dev
```

Verify the available GPIO character devices and library version:

```bash
ls -l /dev/gpiochip*
apt-cache policy libgpiod-dev
gpiodetect --version
```

Start the QEMU target and ensure SSH is reachable at `127.0.0.1:2222`.

From Windows CMD, in the lab directory:

```cmd
run.bat 01_chip_discovery
run.bat 02_line_discovery
run.bat 03_gpio_control
```

The automation script prepares the remote directory, copies the selected source file, builds it on the target with `g++` and `-lgpiodcxx`, runs the resulting program, and reports runtime output. It uses an interactive SSH session for the GPIO control application's Enter-key prompt.

## Virtual Test Architecture

```mermaid
flowchart LR
    subgraph Host["Windows host"]
        A["VS Code and run.bat"]
        B["qmp_inspect.py"]
        C["gpio_signal.py"]
    end
    subgraph VM["QEMU i.MX8MP"]
        APP["C++ application"]
        K["Linux kernel GPIO driver"]
        GPIO["Virtual GPIO controller"]
        QOM["QEMU object tree"]
        APP <--> K
        K <--> GPIO
        QOM -.-> GPIO
    end
    A -->|"SSH/SCP :2222"| APP
    B -->|"QMP :4445"| QOM
    C -->|"QTest :4444"| GPIO
```

QMP is used to discover the QEMU device hierarchy; QTest is used to drive a virtual GPIO input. The Python tools execute on the Windows host, not inside the Linux guest.

## Reproducing the GPIO Event Test

### 1. Enable QEMU test interfaces

Add these options to the existing QEMU launch command. Keep the other machine, storage, kernel, device-tree and networking options unchanged.

```cmd
    -qtest tcp:127.0.0.1:4444,server=on,wait=off ^
    -qmp tcp:127.0.0.1:4445,server=on,wait=off
```

The preceding line of a multiline batch command must end in a caret (`^`). Shut down the guest safely before restarting QEMU with the new options.

Verify the listeners from Windows CMD:

```cmd
netstat -ano | findstr ":444"
```

| Host port | Interface | Purpose |
| --- | --- | --- |
| 2222 | SSH | Deployment and execution |
| 4444 | QTest | Virtual signal injection |
| 4445 | QMP | Virtual hardware inspection |

QTest and QMP provide powerful emulator control interfaces. Keep them bound to localhost, and enable them only in the development environment.

### 2. Discover the virtual GPIO controller

```cmd
python tools\qmp_inspect.py
```

The script connects to QMP, negotiates capabilities using `qmp_capabilities`, and invokes `info qom-tree` through `human-monitor-command`.

The controller path discovered on the tested machine was:

```text
/machine/soc/gpio1
```

Its input array contains GPIO offsets 0 through 31, including `unnamed-gpio-in[7]`. Recheck the QOM tree if the QEMU machine configuration changes.

### 3. Run the application and inspect line ownership

Start the application from Windows CMD:

```cmd
run.bat 03_gpio_control
```

While the application is paused at its Enter-key prompt, open a separate SSH session to the guest and execute:

```bash
sudo gpioinfo gpiochip0
```

Confirm that lines 5, 6 and 7 are claimed by their expected consumers.

### 4. Inject the signal

Prepare the following command in a second Windows CMD window. Press Enter in the application terminal to start event monitoring, then promptly run the Python tool before the ten wait attempts finish.

```cmd
python tools\gpio_signal.py
```

The tool sends the following QTest requests to the controller, with a delay between level changes:

```text
set_irq_in /machine/soc/gpio1 unnamed-gpio-in 7 0
set_irq_in /machine/soc/gpio1 unnamed-gpio-in 7 1
set_irq_in /machine/soc/gpio1 unnamed-gpio-in 7 0
```

The original working host-side command, retained here for reproducibility, was:

```cmd
python -c "import socket,time; s=socket.create_connection(('127.0.0.1',4444)); f=s.makefile('rb'); [(s.sendall(f'set_irq_in /machine/soc/gpio1 unnamed-gpio-in 7 {v}\n'.encode()),print(f.readline().decode()),time.sleep(1)) for v in (0,1,0)]"
```

An `OK` QTest response confirms that the request was accepted. The application's reported rising and falling edges provide independent evidence of event delivery.

### 5. Observe the event sequence

```mermaid
sequenceDiagram
    participant A as C++ application
    participant K as Linux kernel
    participant Q as Virtual GPIO controller
    participant P as Host Python tool

    A->>K: Request events on line 7
    A->>K: event_wait()
    P->>Q: Set input HIGH
    Q->>K: Rising edge interrupt
    K-->>A: Event ready
    A->>K: event_read()
    A->>K: event_wait()
    P->>Q: Set input LOW
    Q->>K: Falling edge interrupt
    K-->>A: Event ready
    A->>K: event_read()
    A->>K: Release requested GPIO lines
```

## Test Results

### Controller and Line Discovery

The controller discovery application reported five controllers with 32 lines each, for a total of 160 GPIO lines. The line discovery application inspected all 32 lines of `gpiochip0`.

### Resource Ownership

Independent inspection with `gpioinfo gpiochip0` showed the following claimed lines while the application was running (spacing normalized):

```text
line 5: unnamed "gpio-output-lab" output active-high [used]
line 6: unnamed "gpio-input-lab"  input  active-high [used]
line 7: unnamed "gpio-event-lab"  input  active-high [used]
```

### Output, Input and Event Detection

Selected lines from the observed runtime output:

```text
GPIO is ON
GPIO Value Line5: 1
GPIO Value Line6: 0

GPIO is OFF
GPIO Value Line5: 0
GPIO Value Line6: 0
Waiting for event...
...
RISING EDGE
FALLING EDGE
Waiting for event...
```

| Test | Observed result | Status |
| --- | --- | --- |
| Controller discovery | 5 controllers, 160 lines | PASS |
| Line discovery | 32 lines on gpiochip0 | PASS |
| Output control and readback | Line 5 reported 1, then 0 | PASS |
| Input read | Line 6 reported logic low | PASS |
| Resource ownership | Correct names and directions on lines 5–7 | PASS |
| Event timeout | Waiting messages when no event arrived | PASS |
| Rising edge detection | RISING EDGE | PASS |
| Falling edge detection | FALLING EDGE | PASS |

See the `results/` directory for captured console output. The original control application was executed under the name `03_gpio_output` before the source was renamed to `03_gpio_control.cpp`. Historical logs may therefore retain the original executable name.

## Limitations

- The tests were conducted in QEMU, not on a physical EVK.
- Output readback confirms the reported logical state, not the physical voltage.
- Line 6 was observed at logic low; both input levels were not independently validated on that line.
- No physical connection or virtual loopback between lines 5 and 6 is assumed.
- The GPIO mapping and QOM path are specific to the tested QEMU machine configuration.
- The Python helper scripts are organized versions of the tested host commands; rerun the scripts after adding them to the repository to confirm equivalent behavior.

## References

| Reference | Use |
| --- | --- |
| [libgpiod v1.6.3 C++ header](https://kernel.googlesource.com/pub/scm/libs/libgpiod/libgpiod/+/refs/tags/v1.6.3/bindings/cxx/gpiod.hpp) | C++ types, signatures, flags and request configuration |
| [libgpiod v1.6.3 C++ examples](https://kernel.googlesource.com/pub/scm/libs/libgpiod/libgpiod/+/refs/tags/v1.6.3/bindings/cxx/examples/) | Reference examples for discovery, input, output and events |
| [Linux GPIO character device API v1](https://kernel.org/doc/html/latest/userspace-api/gpio/chardev_v1.html) | Kernel userspace interface used by libgpiod v1 |
| [QEMU QTest documentation](https://www.qemu.org/docs/master/devel/testing/qtest.html) | Signal injection protocol and device testing |
| [QEMU Machine Protocol specification](https://www.qemu.org/docs/master/interop/qmp-spec.html) | QMP connection and JSON message format |
| [QEMU QMP command reference](https://www.qemu.org/docs/master/interop/qemu-qmp-ref.html) | QMP capabilities and monitor commands |
| [QEMU Object Model](https://www.qemu.org/docs/master/devel/qom.html) | Device composition tree and QOM paths |
| [Debian Bookworm libgpiod-dev](https://packages.debian.org/bookworm/libgpiod-dev) | Development package and version information |
| [Debian Bookworm gpiod](https://packages.debian.org/bookworm/gpiod) | GPIO command-line diagnostic tools |
