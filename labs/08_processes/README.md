# Lab 08 - Linux Process Management

## Overview

This lab investigates how Linux creates, executes, schedules, monitors, synchronizes, and terminates user-space processes. It combines POSIX/Linux process-management APIs in C++17 with command-line diagnostics and controlled experiments on an ARM64 Embedded Linux target.

The lab is a foundation for future robotics applications, process supervisors, inter-process communication (IPC), and multithreading. It is an educational implementation, not a production process supervisor.

## Environment

| Component | Configuration |
|---|---|
| Author | Mohamed Aldreamly |
| Target | NXP i.MX8MP EVK class, emulated with QEMU |
| Operating system | Debian 12 ARM64 |
| Language | C++17 |
| Compiler | Native GCC/G++ on the target |
| Host | Windows |
| Deployment | SSH/SCP through localhost, port 2222 |
| APIs | POSIX and Linux process-management interfaces |

## Project Structure

```text
08_processes/
├── main.cpp
├── README.md
├── result.txt
└── run.bat
```

All experiments are implemented as modes of a single C++ application.

## 1. Process Architecture and Diagnostics

A program is an executable file. A process is an execution instance of a program, with an identity, a virtual address space, execution context, and resources managed by the kernel. Multiple processes can execute the same program independently.

```mermaid
flowchart TB
    F["Executable file: app"]
    F --> A["Process A: PID 846"]
    F --> B["Process B: PID 852"]
    subgraph AR["Process A resources"]
        direction TB
        A1["Virtual address space"]
        A2["Descriptor table"]
        A3["Execution context"]
    end
    subgraph BR["Process B resources"]
        direction TB
        B1["Virtual address space"]
        B2["Descriptor table"]
        B3["Execution context"]
    end
    A --> A1
    A --> A2
    A --> A3
    B --> B1
    B --> B2
    B --> B3
    A1 --> K["Linux Kernel: scheduling, memory, I/O and signals"]
    B1 --> K
```

The example PIDs are from the fork experiment. Individual processes can reference shared kernel resources even when their ordinary address spaces are isolated.

### Process Lifecycle

```mermaid
flowchart LR
    N["Created"] --> R["Running / runnable: R"]
    R -->|wait for event| S["Sleeping: S"]
    S -->|event ready| R
    R -->|stop signal| T["Stopped: T"]
    S -->|stop signal| T
    T -->|SIGCONT| R
    R -->|exit| Z["Zombie: Z"]
    Z -->|parent obtains status| X["Reaped"]
```

This is a simplified lifecycle; Linux also has other states and transitions. A sleeping process is not inherently faulty.

### Diagnostic Commands

| Command | Purpose / diagnostic value |
|---|---|
| `ps -eo pid,ppid,stat,comm --sort=pid \| head -25` | Snapshot of processes, sorted by PID; first 25 output lines |
| `echo $$` | Identify the current interactive shell |
| `ps -p "$$" -o pid,ppid,stat,comm` | Inspect a specific process |
| `cat /proc/$$/status` | Inspect process status, identity, permissions, memory and threads |
| `ps -p 1 -o pid,ppid,stat,comm` | Identify the system init process |
| `ps -C app -o pid,ppid,stat,comm,args` | Find running lab instances and display full command arguments |
| `ps -C app,sleep -o pid,ppid,stat,comm,args` | Observe the replacement of the child executable |
| `echo "$PATH"` | Display the executable search directories |
| `command -v sleep` | Identify how the shell resolves the sleep program |

Important state codes: `R` running/runnable, `S` interruptible sleep, `D` uninterruptible sleep (often I/O), `T` stopped, `Z` zombie, and `I` idle kernel thread. The suffixes `s`, `l`, and `+` indicate a session leader, a multithreaded process, and membership in the foreground process group, respectively.

### Process Identification API

| API | Purpose |
|---|---|
| `getpid()` | Return the calling process's PID |
| `getppid()` | Return its current parent's PID |
| `pid_t` | POSIX process-identifier type |

The `info` mode prints the PID and PPID and waits for input, allowing inspection through procfs.

One observed process was PID 746, PPID 745, state `Ss+`, with one thread, VmSize 5188 KiB, VmRSS 1616 KiB and allowed CPUs 0–3. Sleeping was consistent with waiting for user input. VmSize is virtual address space, not the same as resident RAM; RSS can include shared pages.

## 2. Process Creation – fork()

```cpp
pid_t fork(void);
```

A successful fork creates a child process. Both processes continue at the point after the call, not from the beginning of main. The scheduler decides which process runs first.

| Return value | Context |
|---|---|
| -1 | Failure; no child is created |
| 0 | Child |
| Positive PID | Parent; value identifies the new child |

```mermaid
flowchart TD
    A["Parent: execute fork once"] --> F["Kernel creates child"]
    F --> P["Parent returns child PID"]
    F --> C["Child returns 0"]
    P --> W["waitpid: wait for child"]
    C --> I["Perform child task"]
    I --> E["Child exits"]
    E --> W
    W --> R["Parent resumes and reaps child"]
```

The `fork` mode creates two processes running the same executable. In the recorded run, the parent was PID 846 and the child PID 852; the child's PPID was 846. The parent waited through `waitpid()`, while the child waited for keyboard input.

## 3. Memory Isolation and Copy-on-Write

Fork gives the child a separate virtual address space, initially containing equivalent ordinary private memory contents. Linux uses copy-on-write (COW) so pages need not be copied eagerly: a write to a shared private page can trigger creation of a private writable copy.

```mermaid
flowchart TB
    subgraph Before["Initially: shared physical page"]
        PA["Parent virtual address"] --> M["Physical page: value = 100"]
        CA["Child virtual address"] --> M
    end
    Before -->|child writes| After
    subgraph After["After private page separation"]
        PB["Parent: same virtual address"] --> P["Physical page A: 100"]
        CB["Child: same virtual address"] --> C["Physical page B: 200"]
    end
```

The `memory` mode initializes an integer to 100, forks, changes the child's copy to 200, and waits for the child before inspecting the parent's value.

Observed: both processes printed address `0xffffc3be7764`, while the child displayed 200 and the parent displayed 100. This demonstrates memory isolation and behavior consistent with COW. Physical frame identity and page faults were not measured directly.

## 4. File Descriptor Inheritance

Fork creates a separate descriptor table for the child, but inherited file descriptors refer to the same kernel open file descriptions. An open file description stores the file offset and file status flags. Thus, unlike ordinary private C++ variables, the offset can be shared.

```mermaid
flowchart TD
    P["Parent descriptor table: fd"] --> O["Shared open file description"]
    C["Child descriptor table: fd"] --> O
    O --> F["Temporary file: ABCDEF"]
    O --> S["Shared offset"]
```

### File API

| API | Purpose |
|---|---|
| `mkstemp(char* template)` | Atomically create and open a uniquely named temporary file for reading and writing |
| `unlink(path)` | Remove the directory entry; open references remain valid |
| `write(fd, buffer, count)` | Write bytes and advance the file offset |
| `read(fd, buffer, count)` | Read bytes and advance the file offset |
| `lseek(fd, offset, whence)` | Query or change the file offset |
| `close(fd)` | Release the calling process's descriptor |

The file is created using a writable template such as `/tmp/lab08-fd-XXXXXX`. The X characters are replaced by `mkstemp()`. The name is removed immediately using `unlink()`, so the temporary file is released after its last reference is closed.

```mermaid
sequenceDiagram
    participant P as Parent
    participant K as Shared open file description
    participant C as Child

    P->>K: Write ABCDEF
    P->>K: lseek to offset 0
    P->>C: fork
    C->>K: read 3 bytes
    K-->>C: ABC, offset = 3
    C->>K: close child fd
    C-->>P: Exit; waitpid collects status
    P->>K: lseek with SEEK_CUR
    K-->>P: Offset = 3
    P->>K: read 3 bytes
    K-->>P: DEF, offset = 6
    P->>K: close final fd
```

**Observed:** Child read ABC; Parent offset 3; Parent read DEF. Closing the child's descriptor did not invalidate the parent's descriptor.

## 5. Program Replacement – exec Family

Fork creates a process; exec replaces the executable image inside an existing process. The process keeps its PID but its code, ordinary data, heap, and stack are replaced. File descriptors normally remain open unless marked close-on-exec.

| Function | Argument passing | Executable resolution | Environment |
|---|---|---|---|
| `execl()` | List | Path | Inherited |
| `execlp()` | List | PATH search when no slash | Inherited |
| `execle()` | List | Path | Explicit |
| `execv()` | Vector | Path | Inherited |
| `execvp()` | Vector | PATH search when no slash | Inherited |
| `execve()` | Vector | Path | Explicit |

```cpp
execlp("sleep", "sleep", "30",
       static_cast<char*>(nullptr));
```

The first argument identifies the executable; the second becomes argv[0] by convention; the third becomes argv[1]. The null pointer terminates the variadic argument list. If the name has no slash, execlp searches the directories in PATH. A name with a slash is used as a pathname.

A successful exec does not return. If it fails, it returns -1 and sets errno. The lab's proposed failure mode exits the child with code 127 and maps failure to a nonzero parent exit code.

```mermaid
sequenceDiagram
    participant P as Parent app
    participant C as Child app
    participant K as Kernel
    P->>C: fork()
    C->>K: execlp sleep 30
    K-->>C: Replace image; same PID
    Note over C: Executable now sleep
    P->>K: waitpid()
    C->>K: Normal exit
    K-->>P: Exit status
```

The observed child changed from app to sleep while retaining PID 644 and PPID 638, and exited with code 0.

## 6. Process Synchronization and Reaping

```cpp
pid_t wait(int* status);
pid_t waitpid(pid_t pid, int* status, int options);
```

wait selects any eligible child. waitpid allows selection by PID or process group and supports options for blocking and lifecycle-event monitoring.

| waitpid argument | Meaning |
|---|---|
| pid > 0 | A specific child |
| pid = -1 | Any child |
| pid = 0 | Child in the caller's process group |
| pid < -1 | Child in process group -pid |
| options = 0 | Wait for termination by default |
| WNOHANG | Do not wait if no requested state change is ready |
| WUNTRACED | Also report a stopped child |
| WCONTINUED | Also report a child resumed by SIGCONT |

| Return | Interpretation |
|---|---|
| Positive PID | Status for the identified child is available |
| 0 | No requested state change available (WNOHANG) |
| -1 | Failure; inspect errno |

Common errors include EINTR (interrupted wait), ECHILD (no eligible child), and EINVAL (invalid options). The lab retries interrupted waits.

The returned PID and the output status are distinct: status encodes the event, not merely the child's exit code.

| Status macro | Meaning |
|---|---|
| WIFEXITED(status) | Child terminated normally, including a nonzero exit code |
| WEXITSTATUS(status) | Exit code, valid after WIFEXITED |
| WIFSIGNALED(status) | Child terminated due to a signal |
| WTERMSIG(status) | Terminating signal, valid after WIFSIGNALED |
| WIFSTOPPED(status) | Child stopped |
| WSTOPSIG(status) | Stop signal, valid after WIFSTOPPED |
| WIFCONTINUED(status) | Child resumed |

```mermaid
flowchart TD
    A["waitpid"] --> B{"Return value?"}
    B -->|Positive PID| C["Interpret status macros"]
    B -->|0| D["Perform other work, optionally retry"]
    D --> A
    B -->|-1| E{"EINTR?"}
    E -->|Yes| A
    E -->|No| F["Report failure"]
```

The `waitblock` mode blocks until a child completes. The `waitnonblock` mode checks child status periodically and performs other work between checks. A one-second sleep avoids busy-waiting; it is still polling.

## 7. Zombie and Orphan Processes

### Zombie: child has terminated, parent has not reaped

```mermaid
flowchart LR
    A["Child running"] -->|exit 42| Z["Zombie: PID and termination status retained"]
    Z -->|waitpid by parent| R["Reaped"]
```

A zombie cannot execute or consume CPU time, but it retains a kernel process-table entry until reaped. The `zombie` mode intentionally delays waitpid until the user presses Enter.

Observed: parent 18431; child 18915 had state Z+ and was shown as defunct. After the parent called waitpid, it reported exit code 42.

### Orphan: original parent terminates while the child still exists

```mermaid
flowchart TB
    O["Observer process"] --> P["Intermediate parent"]
    P --> C["Grandchild"]
    P -->|terminates| E["Kernel reparents grandchild"]
    E --> I["New parent: systemd (PID 1), or nearest living subreaper"]
    I --> C
    O -->|waitpid| R["Reap intermediate parent"]
```

The observer keeps the SSH session active. The intermediate parent exits after creating its own child. The grandchild retains its PID, obtains a new PPID and continues its work. The observer can reap the intermediate parent, but it cannot reap the reparented grandchild unless it is configured as a child subreaper. This advanced Linux supervision mechanism is discussed but not implemented in the lab.

Observed in one run: original parent 19033, child 19034, new PPID 1. A separate ps snapshot showed an observer (19063) and an app process (19072) with PPID 1.

## 8. Signals and Process Control

### 8.1 Signal Architecture

A signal is an asynchronous notification delivered by the kernel to a process or thread. Its source can be a user command, another process, or the kernel itself. A process can have the default disposition, an installed handler, or an ignore disposition for signals that permit it. A signal mask can temporarily block delivery of eligible signals.

```mermaid
flowchart TD
    A["Terminal / another process / kernel"] --> B["Signal generated"]
    B --> C{"Signal blocked?"}
    C -->|Yes| D["Pending signal"]
    D -->|Unblocked| E["Asynchronous delivery"]
    D -->|sigwaitinfo| J["Synchronous signal acceptance"]
    C -->|No| E
    E --> F{"Disposition"}
    F --> G["Default action"]
    F --> H["Registered handler"]
    F --> I["Ignore (where permitted)"]
```

Standard signals may coalesce; they are not a general-purpose event queue. SIGSTOP and SIGKILL cannot be caught, ignored or blocked.

| Signal (ARM64 Linux) | Number | Purpose / usual default action |
|---|---:|---|
| SIGINT | 2 | Interrupt / terminate |
| SIGKILL | 9 | Forced termination |
| SIGTERM | 15 | Termination request / default termination |
| SIGCHLD | 17 | Notification of child state change |
| SIGCONT | 18 | Continue a stopped process |
| SIGSTOP | 19 | Stop process execution |

Use symbolic constants in source code. A successful signal send is not proof that the expected lifecycle transition has already happened.

### 8.2 Signal Dispatch and Confirmation

```cpp
int kill(pid_t pid, int sig);
```

For positive pid, kill sends the selected signal to that process, subject to permissions. The result is 0 for success or -1 with errno for failure. Despite its name, kill is a general signal-sending API.

| API or option | Role in the control experiment |
|---|---|
| kill(child_pid, SIGSTOP) | Request temporary stop |
| waitpid(child_pid, &status, WUNTRACED) | Obtain stop event |
| WIFSTOPPED / WSTOPSIG | Check and identify stop |
| kill(child_pid, SIGCONT) | Request resume |
| waitpid(child_pid, &status, WCONTINUED) | Obtain continue event |
| WIFCONTINUED | Confirm resume |
| kill(child_pid, SIGTERM) | Request termination |
| waitpid(child_pid, &status, 0) | Obtain termination status and reap |
| WIFSIGNALED / WTERMSIG | Confirm signal termination |

```mermaid
sequenceDiagram
    participant P as Parent
    participant K as Kernel
    participant C as Child

    Note over C: Waiting using pause()
    P->>K: kill(SIGSTOP)
    K->>C: Stop
    P->>K: waitpid(WUNTRACED)
    K-->>P: Stopped, signal 19

    P->>K: kill(SIGCONT)
    K->>C: Resume
    P->>K: waitpid(WCONTINUED)
    K-->>P: Continued

    P->>K: kill(SIGTERM)
    K->>C: Terminate
    P->>K: waitpid(0)
    K-->>P: Signal 15, child reaped
```

`pause()` suspends the calling process until an appropriate signal is caught or the process terminates. A loop containing pause does not busy-wait. The control experiment validates each expected transition before requesting the next.

The helper `wait_child()` wraps waitpid and retries EINTR. The helper `cleanup_child()` attempts to terminate and reap a remaining child after an error. This helper is educational; a production version should check kill and wait results, report failures, and apply a defined timeout/escalation policy.

### 8.3 Signal Handler and Graceful Shutdown

```cpp
int sigaction(int signum, const struct sigaction* act,
              struct sigaction* oldact);
```

| API / field | Purpose |
|---|---|
| sigaction | Configure a signal's disposition |
| sa_handler | Pointer to handler receiving the signal number |
| sa_mask | Additional signals blocked while the handler executes |
| sa_flags | Handler behavior options (0 in this lab) |
| sigemptyset | Initialize an empty signal set |
| volatile sig_atomic_t | Single-thread signal-handler notification flag |

The signal that triggered the handler is normally blocked during its execution unless configured otherwise. The lab installs handlers for SIGINT and SIGTERM.

```cpp
volatile sig_atomic_t stop_signal = 0;

void handle_stop(int signum)
{
    stop_signal = signum;
}
```

```mermaid
sequenceDiagram
    participant U as User / Sender
    participant K as Kernel
    participant M as Main application
    participant H as Signal handler
    M->>K: sigaction(SIGINT / SIGTERM)
    Note over M: Normal working loop
    U->>K: kill -TERM PID
    K->>H: Deliver SIGTERM
    H->>H: stop_signal = 15
    H-->>M: Resume interrupted execution
    M->>M: Exit loop, release resources
    M->>K: Normal exit
```

The handler only requests shutdown; actual output, cleanup and normal exit are performed in ordinary application context. The handler must not call unsafe operations such as C++ stream output, allocation, or locking. This is a single-thread design; volatile sig_atomic_t is not a general thread-synchronization primitive.

### 8.4 Event-Driven Child Monitoring with SIGCHLD

The final mode uses synchronous signal acceptance rather than an asynchronous handler or periodic polling.

| API / value | Function |
|---|---|
| sigset_t | Set of signals |
| sigemptyset(&signals) | Start with an empty set |
| sigaddset(&signals, SIGCHLD) | Add child notifications to the set |
| sigprocmask(SIG_BLOCK, &signals, &old_mask) | Block normal delivery and save previous mask |
| sigwaitinfo(&signals, &info) | Wait for and synchronously accept a matching pending signal |
| siginfo_t | Signal metadata; si_pid identifies the reported sender/child in a kernel-generated child notification |
| waitpid(child_pid, &status, WNOHANG) | Check the child's state and reap on termination |
| sigprocmask(SIG_SETMASK, &old_mask, nullptr) | Restore the prior signal mask |

```mermaid
sequenceDiagram
    participant P as Parent
    participant K as Kernel
    participant C as Child

    P->>K: Block SIGCHLD before fork
    P->>K: fork()
    K->>C: Child inherits mask
    C->>K: Restore mask
    P->>K: sigwaitinfo(SIGCHLD)
    Note over P: Blocked waiting for event, not polling
    C->>K: _exit(42)
    K-->>P: Pending SIGCHLD accepted
    P->>K: waitpid(child, WNOHANG)
    K-->>P: Exit status, child reaped
    P->>K: Restore original signal mask
```

Blocking SIGCHLD before fork avoids losing the notification if the child exits before the parent enters sigwaitinfo. Blocking does not delete the signal: it can remain pending until accepted. The signal notifies the parent, while waitpid obtains the actual termination status and reaps the child. This mode handles one child. A multi-child design must drain all ready statuses after a notification since standard signals can coalesce.

The SIGCHLD mode was added by the author; no runtime transcript was supplied. Its expected output is documented separately in result.txt, not presented as an observed result.

## Build and Run

The run.bat script automates remote directory preparation, SCP source transfer, native ARM64 compilation with C++17 and warning checks, and execution through SSH.

```cmd
run.bat info
run.bat fork
run.bat memory
run.bat fd
run.bat exec
run.bat execfail
run.bat waitblock
run.bat waitnonblock
run.bat zombie
run.bat orphan
run.bat control
run.bat signal
run.bat sigchld
```

The execfail mode is the proposed negative test; confirm that this mode and its argument validation are present in the final source before running. The information and fork/zombie experiments require an interactive terminal. Use a separate Debian terminal for process inspection or targeted signal commands.

## Validation Summary

| Test | Evidence status |
|---|---|
| Linux process discovery | User-reported completion |
| Process ID / PPID / procfs inspection | Observed PASS |
| Parent/child creation and termination | Observed PASS |
| Memory isolation | Observed PASS |
| File descriptor inheritance | Observed PASS |
| Program replacement | Observed PASS |
| Exec failure | Expected; runtime not verified |
| Blocking wait | Observed PASS |
| Non-blocking wait | Observed PASS |
| Zombie reaping | Observed PASS |
| Orphan reparenting | Observed PASS |
| Manual signal control | User-reported success; raw log not supplied |
| Programmatic stop/resume/terminate | Observed PASS |
| Graceful shutdown using sigaction | User-reported success; raw log not supplied |
| Event-driven SIGCHLD | Added; runtime not verified |

Detailed diagnostic observations, actual execution excerpts, and explicitly labeled expected outputs are in result.txt. Not every test had a numeric process exit code captured.

## Scope and Limitations

- This lab targets a single-thread process model and a controlled educational environment.
- The orphan experiment uses an observer and bounded delays to keep the SSH session active.
- The observer does not reap an orphan adopted by systemd.
- The COW example demonstrates memory isolation, not direct physical frame measurements.
- Signal flags and child monitoring demonstrate core concepts, not a fault-tolerant production supervisor.
- Runtime verification of the final SIGCHLD example and the proposed exec failure case remains outstanding in the supplied evidence.
- Process groups, multi-child supervision, Subreaper, advanced signal masks, timeouts and IPC are reserved for later labs/projects.

## References

- [Linux process status (ps)](https://man7.org/linux/man-pages/man1/ps.1.html)
- [Process status in procfs](https://man7.org/linux/man-pages/man5/proc_pid_status.5.html)
- [getpid / getppid](https://man7.org/linux/man-pages/man2/getpid.2.html)
- [fork](https://man7.org/linux/man-pages/man2/fork.2.html)
- [open and open file descriptions](https://man7.org/linux/man-pages/man2/open.2.html)
- [mkstemp](https://man7.org/linux/man-pages/man3/mkstemp.3.html)
- [unlink](https://man7.org/linux/man-pages/man2/unlink.2.html)
- [lseek](https://man7.org/linux/man-pages/man2/lseek.2.html)
- [exec family](https://man7.org/linux/man-pages/man3/exec.3.html)
- [execve](https://man7.org/linux/man-pages/man2/execve.2.html)
- [wait / waitpid](https://man7.org/linux/man-pages/man2/waitpid.2.html)
- [Signal overview](https://man7.org/linux/man-pages/man7/signal.7.html)
- [kill](https://man7.org/linux/man-pages/man2/kill.2.html)
- [sigaction](https://man7.org/linux/man-pages/man2/sigaction.2.html)
- [Signal safety](https://man7.org/linux/man-pages/man7/signal-safety.7.html)
- [sigprocmask](https://man7.org/linux/man-pages/man2/sigprocmask.2.html)
- [sigwaitinfo](https://man7.org/linux/man-pages/man2/sigwaitinfo.2.html)
