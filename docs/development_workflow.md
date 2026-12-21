# Embedded Linux Development Workflow

## 1. Overview

Applications are developed on a Windows host using
Visual Studio Code and deployed to an ARM64 Linux
target running inside QEMU.

The current workflow uses remote native compilation.
Source code is transferred to the target, compiled
using GCC, and executed within Debian Linux.

## 2. System Architecture

```mermaid
flowchart TD
    subgraph Host["Windows Development Host"]
        A["Visual Studio Code"] --> B["C++ Source Code"]
        B --> C["Deployment Script"]
        B --> J["Git Repository"]
    end

    C -->|SCP - File Transfer| D
    C -->|SSH - Remote Commands| E

    subgraph Target["QEMU - NXP i.MX8MP"]
        D["Source Files"] --> E["ARM64 GCC Compiler"]
        E --> F["ELF Executable"]
        F --> G["Application Execution"]
        F --> H["Debugging and Analysis"]
        G --> I["Hardware Interfaces"]
    end
```

## 3. Workspace Organization

Host workspace:

```text
F:\embedded-linux-application-development
```

Target workspace:

```text
/home/debian/EmbeddedLinux
```

The source code and project documentation are
maintained on the host. The target is used for
compilation, execution, and hardware testing.

## 4. SSH Connection

SSH provides access to the Linux target and allows
commands to be executed remotely.

```cmd
ssh -i "%USERPROFILE%\.ssh\id_ed25519_nxp" -p 2222 debian@127.0.0.1
```

| Option | Description |
|---|---|
| -i | Specify the private key file |
| -p | Specify the SSH connection port |
| debian | Target username |
| 127.0.0.1 | Host loopback address |

SSH authentication uses an ED25519 key pair.
Private keys and passphrases must not be committed
to the source repository.

## 5. Remote Command Execution

SSH can execute Linux commands directly from Windows
without opening an interactive shell.

```cmd
ssh -i "%USERPROFILE%\.ssh\id_ed25519_nxp" -p 2222 debian@127.0.0.1 "uname -m"
```

Expected architecture:

```text
aarch64
```

## 6. Source File Transfer

SCP transfers source files from the development
host to the Linux target.

Example from Lab01:

```cmd
scp -i "%USERPROFILE%\.ssh\id_ed25519_nxp" -P 2222 main.cpp debian@127.0.0.1:~/EmbeddedLinux/labs/01_cpp_compilation/
```

Note that SSH uses lowercase `-p`, while SCP uses
uppercase `-P` for the port number.

## 7. Compilation

The source code is compiled using GCC on the ARM64
target.

```bash
g++ -std=c++17 -Wall -Wextra -g main.cpp -o app
```

| Compiler Option | Purpose |
|---|---|
| -std=c++17 | Select the C++17 standard |
| -Wall | Enable common warnings |
| -Wextra | Enable additional warnings |
| -g | Include debugging information |
| -o app | Specify the output executable |

## 8. Execution and Verification

```bash
./app
file app
```

Additional inspection tools include:

| Tool | Purpose |
|---|---|
| readelf | Inspect ELF structures |
| objdump | Inspect machine instructions |
| ldd | List dynamic library dependencies |
| gdb | Debug application execution |

## 9. Build and Deployment Automation

A Windows batch script automates the complete
development cycle.

```mermaid
flowchart TD
    A["Edit and Save Source Code"] --> B["Run Deployment Script"]
    B --> C["Transfer Source Code"]
    C --> D{"Transfer Successful?"}
    D -->|No| E["Stop and Report Error"]
    D -->|Yes| F["Compile Application"]
    F --> G{"Compilation Successful?"}
    G -->|No| E
    G -->|Yes| H["Execute Application"]
    H --> I["Verify Results"]
```

The deployment process must stop if file transfer
or compilation fails.

## 10. Native vs Cross Compilation

| Feature | Remote Native | Cross Compilation |
|---|---|---|
| Source Development | Windows | Windows |
| Compilation | ARM64 target | Development host |
| Execution | ARM64 target | ARM64 target |
| Current Status | Implemented | Planned |

## 11. Laboratory Workflow

Each laboratory follows the same engineering process:

1. Identify the application requirements.
2. Discover available hardware interfaces.
3. Research compatible libraries and APIs.
4. Review documentation and examples.
5. Implement the application.
6. Build and deploy the application.
7. Test and verify the results.
8. Document the implementation.
9. Commit the changes using Git.

## References

- [Environment Setup](environment_setup.md)
- [Lab01 - C++ Compilation](../labs/01_cpp_compilation/README.md)