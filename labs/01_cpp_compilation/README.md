# Lab 01 — C++ Compilation and Remote Deployment

## Objective

Develop, deploy, compile, and execute a C++ application
on an ARM64 embedded Linux target.

## Files

| File | Description |
|---|---|
| main.cpp | C++ application source code |
| run.bat | Automated deployment and execution script |
| README.md | Laboratory documentation |
| results/execution_log.txt | Recorded execution results |

## Prerequisites

- Running QEMU target
- Configured SSH connection
- GCC/G++ installed on the target
- Existing remote laboratory directory

## Build and Run

From Windows CMD or the VS Code terminal:

```cmd
run.bat
```

The script transfers the application source code,
compiles it remotely, executes the resulting binary,
and inspects the executable format.

## Verified Results

| Test | Result |
|---|---|
| Source Deployment | Passed |
| ARM64 Native Compilation | Passed |
| Application Execution | Passed |
| ELF Architecture Verification | Passed |
| Deployment Automation | Passed |

## Executable Characteristics

- ELF 64-bit executable
- ARM AArch64 architecture
- Position-independent executable (PIE)
- Dynamically linked
- Debug information included
- Not stripped

## Key Concepts

- Remote native compilation
- ARM64 executable generation
- SSH and SCP
- Build automation
- Error handling in deployment scripts

## Documentation

- [Environment Setup](../../docs/environment_setup.md)
- [Development Workflow](../../docs/development_workflow.md)
- [Execution Log](results/execution_log.txt)

## Status

Completed.