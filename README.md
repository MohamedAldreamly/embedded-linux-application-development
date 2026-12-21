# Embedded Linux Application Development

A hands-on engineering portfolio focused on embedded
Linux application development, hardware interfacing,
remote deployment, and software testing.

## Development Platform

| Component | Configuration |
|---|---|
| Target | NXP i.MX 8M Plus EVK (QEMU) |
| Architecture | ARM64 |
| Operating System | Debian 12 |
| Host | Windows 10 |
| IDE | Visual Studio Code |
| Languages | C++, Python, Bash |

## Project Objectives

- Develop embedded Linux userspace applications.
- Discover and interact with hardware interfaces.
- Research and utilize Linux libraries and APIs.
- Automate software deployment and execution.
- Build and test reusable application components.
- Integrate acquired skills into engineering projects.

## Documentation

- [Environment Setup](docs/environment_setup.md)
- [Development Workflow](docs/development_workflow.md)

## Laboratory Roadmap

| Lab | Topic | Status |
|---|---|---|
| 01 | [C++ Compilation and Deployment](labs/01_cpp_compilation/) | Completed |
| 02 | GPIO Programming | Planned |
| 03 | UART Communication | Planned |
| 04 | I2C Communication | Planned |
| 05 | SPI Communication | Planned |
| 06 | PWM Programming | Planned — Reference implementation |

Hardware-dependent tests are subject to QEMU support.

## Repository Structure

```text
embedded-linux-application-development/
├── README.md
├── .gitignore
├── docs/
│   ├── environment_setup.md
│   └── development_workflow.md
└── labs/
    └── 01_cpp_compilation/
```

## Development Methodology

Research → Design → Implementation → Deployment
→ Testing → Documentation

## Continuous Integration

GitHub Actions is configured to perform:

- ARM64 cross-compilation.
- Compiler warning and error checking.
- ELF architecture verification.
- Application smoke testing using QEMU User Mode.

Hardware-specific tests are performed separately
on the emulated NXP target.

## Author

Mohamed Aldreamly

Mechatronics Engineering | Embedded Systems | Robotics

## Project Status

Under active development.