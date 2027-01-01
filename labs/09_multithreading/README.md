# Lab 09 — Multithreading & Synchronization

Part of [Embedded Linux Application Development](https://github.com/MohamedAldreamly/embedded-linux-application-development).

This lab investigates how Linux schedules threads within a process and how C++17 applications coordinate concurrent access to shared resources. It progresses from inspecting real kernel-managed threads to implementing a synchronized producer–consumer system and a signal-driven shutdown sequence.

| Item | Details |
|---|---|
| Author | Mohamed Aldreamly |
| Target | NXP i.MX8MP EVK-class target (QEMU simulation) |
| Architecture | ARM64 / AArch64 |
| Operating system | Debian 12 |
| Language | C++17 |
| Development host | Windows, VS Code |
| Deployment | SSH and SCP via automated batch script |
| Threading interfaces | C++ standard library, POSIX threads, Linux process interfaces |

> **Evidence policy:** This README describes the implemented/design exercises and their intended behavior. [result.txt](result.txt) separates captured terminal evidence, activities reported completed without retained logs, and expected-only results. The final source file and all test runs were not independently inspected for this documentation. Example outputs are labeled; they are not fabricated board logs.

## Contents

1. [Project structure and execution](#1-project-structure-and-execution)
2. [Thread architecture and Linux discovery](#2-thread-architecture-and-linux-discovery)
3. [Thread creation](#3-thread-creation)
4. [Thread lifetime: join and detach](#4-thread-lifetime-join-and-detach)
5. [Shared memory and data races](#5-shared-memory-and-data-races)
6. [Mutex and lock management](#6-mutex-and-lock-management)
7. [Atomic operations and memory ordering](#7-atomic-operations-and-memory-ordering)
8. [Condition variables](#8-condition-variables)
9. [Producer–consumer architecture](#9-producerconsumer-architecture)
10. [Deadlock and avoidance](#10-deadlock-and-avoidance)
11. [Graceful thread shutdown](#11-graceful-thread-shutdown)
12. [Verification, design rules and limitations](#12-verification-design-rules-and-limitations)
13. [References](#13-references)

## 1. Project structure and execution

```text
labs/09_multithreading/
├── main.cpp       # All experiments selected through CLI modes
├── run.bat        # Automated deployment, build and execution
├── README.md      # Technical reference and diagrams
└── result.txt     # Captured logs and clearly identified expected results
```

### Development workflow

```mermaid
flowchart LR
    A["Windows<br>VS Code + main.cpp"] --> B["run.bat MODE"]
    B --> C["SSH: create remote build directory"]
    C --> D["SCP: transfer main.cpp"]
    D --> E["Debian ARM64 target<br>g++ -std=c++17 -pthread"]
    E --> F["build/app MODE"]
    F --> G["Interactive output and exit status"]
    H["Second Debian terminal"] --> I["ps, /proc, kill"]
    I -. "Observe running application" .-> F
```

Run from the lab directory:

```bat
run.bat create
```

The batch script automates the build and execution on the target; no separate manual build is needed. It uses SSH on `127.0.0.1:2222` (the QEMU SSH forward), transfers the source to `~/EmbeddedLinux/labs/09_multithreading`, and invokes the target GCC toolchain with C++17, warnings and `-pthread`. GCC's `-pthread` option enables the appropriate POSIX-thread build/link configuration; it should be used consistently for compilation and linking. SSH uses a pseudo-terminal for interactive tests.

### Application modes

The intended dispatcher accepts the following modes. The intentionally blocked `deadlock` exercise must run through the script's special timeout wrapper.

| Mode | Main exercise | Main API / concept |
|---|---|---|
| `create` | Create a worker and inspect its identity | `std::thread`, `getpid()`, `gettid()` |
| `join` | Inspect completed-but-unjoined worker | `join()`, `joinable()` |
| `detach` | Separate a running thread from its C++ owner | `detach()`, object scope |
| `shared` | Modify a variable in shared process memory | `std::ref()`, join synchronization |
| `race` | Demonstrate unsafe concurrent increments | Data race, lost update, UB |
| `mutex` | Protect the shared counter | `std::mutex`, `std::lock_guard` |
| `unique` | Compare blocking and nonblocking acquisition | `std::unique_lock`, `try_lock()` |
| `atomic` | Atomically increment a shared counter | `std::atomic<int>`, `fetch_add()` |
| `condition` | Publish data and wake one waiter | `wait()`, `notify_one()` |
| `condall` | Publish data and wake two waiters | `notify_all()` |
| `condtimeout` | Wait for absent data with a deadline | `wait_for()` |
| `queue` | Send five samples through a shared FIFO | Producer–consumer pattern |
| `deadlock` | Deliberately create circular lock dependency | Opposite acquisition order, bounded run |
| `deadlockfree` | Acquire two mutexes together | `std::scoped_lock` |
| `shutdown` | Stop periodic workers on SIGINT/SIGTERM | `pthread_sigmask()`, `sigwait()`, CV, join |

In the `deadlock` mode, the script selects `timeout --kill-after=2s 20s ./build/app deadlock` instead of the normal execution command. The timeout is part of the test, not a cure for a deadlocked design.

## 2. Thread architecture and Linux discovery

Lab 08 demonstrated that `fork()` creates separate processes with separate virtual address spaces (typically copy-on-write initially). Threads, by contrast, execute within a common process address space. The kernel can schedule each thread independently.

```mermaid
flowchart TB
    subgraph P["One Linux user-space process — TGID / PID"]
        direction TB
        subgraph EXEC["Independent execution contexts"]
            direction LR
            T0["Main thread<br>TID = PID<br>Stack, registers, PC"]
            T1["Sensor thread<br>Own TID<br>Stack, registers, PC"]
            T2["Network thread<br>Own TID<br>Stack, registers, PC"]
        end
        M["Shared virtual address space<br>Code, globals, heap, mappings"]
        F["Shared file descriptor table"]
        T0 --> M
        T1 --> M
        T2 --> M
        T0 --> F
        T1 --> F
        T2 --> F
    end
    K["Linux scheduler<br>Runnable, sleeping, stopped, etc."]
    K <--> T0
    K <--> T1
    K <--> T2
```

| Resource | Process threads | Independent processes |
|---|---|---|
| Virtual address space | Shared | Separate unless explicitly shared |
| Global/static objects and heap | Shared | Normally separate |
| Stack, execution registers, program counter | Per thread | Per execution context |
| File descriptors | Shared descriptor table | Separate tables (forked descriptors may refer to the same open file description) |
| Signal mask | Per thread | Per thread/process execution context |
| Signal dispositions | Process-wide | Separate per process |
| Linux TID | Identifies a thread | Identifies a task |
| PID / thread group ID | Common to threads of the process | Different for separate processes |

A thread's stack is a distinct allocation and execution context, **not a private address space**. Another thread can access a valid address within it when lifetime and synchronization rules are respected.

### PID, TID and TGID

`getpid()` returns the process ID (the thread group ID on Linux). `gettid()` is a Linux-specific interface that returns the calling thread's kernel ID. The main thread is the thread-group leader, so its TID equals the PID. Other threads have distinct TIDs. `std::thread::id` and `pthread_t` are different identifiers; do not assume they are numerically equal to Linux TIDs.

```mermaid
flowchart TB
    I["systemd (PID 1)"] --> P["systemd-timesyncd<br>PID 321, PPID 1, NLWP 2"]
    P --> A["Main thread<br>TID 321"]
    P --> B["sd-resolve<br>TID 326"]
```

The diagram uses the values in the captured discovery output. Two rows with PID 321 had TIDs 321 and 326; they belong to one process, not two child processes.

### Diagnostic commands

| Command | Purpose and parameters |
|---|---|
| `ps -eLf` | `-e`: all processes; `-L`: list threads; `-f`: full-format columns, including LWP and NLWP on this system. Inspect all tasks. |
| `ps -eL -o pid,ppid,tid,nlwp,stat,comm` | `-o`: select fields explicitly. Compare process membership, thread IDs, thread count, state and name. |
| `ps -L -p 321 -o pid,ppid,tid,nlwp,stat,comm` | `-p 321`: restrict the view to a known process. Replace its PID if the service restarted. |
| `ls /proc/321/task/` | Enumerate kernel TIDs belonging to that process. |
| `cat /proc/321/task/326/status` | Inspect a specific thread's status and masks. |
| `ps -L -C app -o pid,ppid,tid,nlwp,stat,comm` | `-C app`: select the executable name; `-L`: include each thread. Multiple instances may appear. |
| `ps -L -C app -o pid,tid,stat,wchan:32,comm` | `wchan:32`: display kernel wait-channel name using width 32, when available. |
| `ps -C app -o pid,args` | Locate the exact process instance and its mode before sending a signal. |

`NLWP` is the number of lightweight processes/threads in the group, including the main thread. `LWP` is the thread ID in the full-format output. In the observed states `Ssl+`, `S` indicates interruptible sleep, lower-case `s` indicates a session leader, lower-case `l` indicates a multithreaded process, and `+` denotes foreground process-group membership.

Kernel workers such as `ksoftirqd/0`, `migration/0` or `kworker/0:0` are kernel-managed tasks; many are listed with `kthreadd` as parent. This lab focuses on user-space application threads.

## 3. Thread creation

### From C++ to the operating system

```mermaid
flowchart TB
    A["Application: std::thread(worker_task)"]
    B["GNU C++ standard library (libstdc++)"]
    C["POSIX threading implementation<br>pthread_create"]
    D["Linux task creation<br>shared process resources"]
    E["Scheduler dispatches task"]
    A --> B --> C --> D --> E
```

This is the conceptual implementation path on GNU/Linux, not a C++ requirement that every platform use POSIX. The C++ API is portable; POSIX and Linux interfaces expose lower-level operating-system capabilities.

| Operation | C++ | POSIX concept |
|---|---|---|
| Create | `std::thread(f, args...)` | `pthread_create()` |
| Wait for completion | `join()` | `pthread_join()` |
| Detach | `detach()` | `pthread_detach()` |
| Obtain native handle | `native_handle()` | `pthread_t` on typical GNU/Linux implementations |
| Current C++ identity | `std::this_thread::get_id()` | Not the same identifier as `gettid()` |
| Pause only current thread | `std::this_thread::sleep_for(duration)` | Timed wait via platform facilities |

The function supplied to the `std::thread` constructor is eligible to execute immediately, subject to OS scheduling. There is no separate start call. Arguments are normally copied or moved into internal storage. Use `std::ref` when the worker function intentionally receives a reference to an existing object.

Key experiment:

```cpp
void worker_task()
{
    std::cout << "Worker: PID=" << getpid()
              << ", TID=" << gettid() << std::endl;
    std::this_thread::sleep_for(std::chrono::seconds(30));
}

// In the main thread:
std::thread worker(worker_task);
worker.join();
```

```mermaid
sequenceDiagram
    participant M as Main thread
    participant K as Linux / pthread runtime
    participant W as Worker
    M->>K: std::thread(worker_task)
    K-->>M: C++ thread object constructed
    K->>W: Schedule worker task
    par Main waits
        M->>K: worker.join()
        Note over M: Caller blocks until completion
    and Worker sleeps
        W->>W: getpid(), gettid()
        W->>K: sleep_for(30 s)
        K-->>W: Timer expiration
    end
    W-->>K: Thread exits
    K-->>M: Join returns
```

### Observed on the target

During one run the process had PID 608 and two TIDs (608, 614). A subsequent wait-channel inspection gave:

```text
    PID     TID STAT WCHAN                            COMMAND
    645     645 Ssl+ futex_wait_queue                 app
    645     652 Ssl+ hrtimer_nanosleep                app
```

The main thread was sleeping in a futex-related wait while joining; the worker was sleeping in the kernel's high-resolution timer path. Sleeping tasks do not continuously occupy a CPU. Exact wait-channel symbols depend on the kernel and visibility permissions; they are observations, not portable requirements. A mutex or join implementation can use user-space fast paths and kernel-assisted waits when necessary.

## 4. Thread lifetime: join and detach

A `std::thread` object is a management handle, not the thread's stack, kernel task or execution itself. The object's lifetime and the worker's execution lifetime can differ.

```mermaid
flowchart TD
    A["Default constructed C++ thread object<br>joinable = false"] --> B["Construct or move in running worker<br>joinable = true"]
    B --> C["Worker function returns<br>may still be joinable"]
    B --> J["Call join"]
    C --> J
    J --> K["Wait until worker exits if necessary<br>then release association"]
    B --> D["Call detach"]
    C --> D
    D --> E["Association removed immediately<br>worker continues if still running"]
    K --> G["joinable = false"]
    E --> G
    G --> H["Destructor safe"]
    B --> X["Destroy while still joinable"]
    C --> X
    X --> Z["std::terminate"]
```

| Interface | Behavior / return |
|---|---|
| `std::thread()` | Empty handle, no worker. |
| `std::thread(f, args...)` | Creates execution context; creation may throw `std::system_error`. |
| `join()` | Returns `void`; waits for completion of the associated thread. Successful completion establishes synchronization with the joining thread. |
| `detach()` | Returns `void`; removes the association without waiting. Remaining thread resources are reclaimed when the worker exits. |
| `joinable()` | Returns `bool`; whether the object still has an associated thread, not whether it is currently executing. |
| `get_id()` | Returns C++ thread identifier; default ID for a handle without a thread. |
| `native_handle()` | Gives the implementation-defined native handle; use only when needed for native interfaces. |
| Destructor | Calls `std::terminate()` if the handle is still joinable. |
| `hardware_concurrency()` | A hint about concurrent hardware execution; may return zero and is not a guaranteed CPU allocation. |

### Join

```mermaid
sequenceDiagram
    participant M as Main
    participant W as Worker
    M->>W: Create
    par Work
        M->>M: Other tasks
    and
        W->>W: Execute
    end
    M->>W: join()
    Note over M: Only calling thread waits
    W-->>M: Completion
    M->>M: joinable is false
    M->>M: Destroy handle at end of scope
```

In `run_join()`, the worker runs for five seconds. The main thread waits for Enter before calling join. Let the worker finish; `joinable()` is still true. After join it is false. Join itself does not destroy the C++ object.

### Detach

```mermaid
sequenceDiagram
    participant M as Main
    participant O as C++ thread object
    participant W as Worker execution
    M->>O: Construct inside inner scope
    O->>W: Create thread
    M->>O: detach()
    Note over O,W: Association removed
    M->>O: Leave scope / destructor
    Note over W: Worker may still execute
    W->>W: Finish
    Note over M: Main remains alive until Enter
```

The inner braces of `run_detach()` deliberately end the object's lifetime before the worker necessarily finishes. The detached worker cannot subsequently be joined through that handle; a detached thread does not become a separate process, and returning from main ends the process including its remaining threads. Detaching is not a suitable substitute for a shutdown protocol. The detached worker in the lab does not borrow locals from the destroyed scope.

Thread resource reclamation is managed by the implementation; it does not automatically free arbitrary heap allocations or close process-wide file descriptors assigned by application code. A joinable object with completed execution still needs join or detach. Do not call join on itself, join an already non-joinable handle, or access the same management object unsafely from several threads.

## 5. Shared memory and data races

### Shared state by reference

The `shared` mode uses a main-thread local variable:

```cpp
void update_value(int& value)
{
    value = 200;
    std::cout << "Worker: value=" << value
              << ", Address=" << &value << std::endl;
}

// Main thread:
int value = 100;
std::thread worker(update_value, std::ref(value));
worker.join();
// Reading value here is synchronized with the completed worker write.
```

```mermaid
flowchart LR
    subgraph Processes["fork: separate virtual address spaces"]
        P["Parent: value = 100"] --> C["Child's copy: value = 200"]
        P --> PE["Parent remains 100"]
    end
    subgraph Threads["One address space: explicit reference"]
        M["Main owns int value"] --> V["Same address<br>100 becomes 200"]
        W["Worker receives int reference"] --> V
        V --> J["Main joins, then reads 200"]
    end
```

Passing `std::ref(value)` preserves reference semantics if the function accepts a reference; passing a value to a by-value parameter constructs an independent copy. `std::ref` does not extend the object's lifetime. The main local must outlive the worker, and the main must not access it concurrently without appropriate synchronization. The experiment joins before reading.

### Data race vs logical race

A **data race** in C++ is a conflicting access to the same memory location by different threads, at least one of which is non-atomic writing, without the required happens-before ordering. It produces undefined behavior. A **race condition** more broadly means the correctness of a result depends on execution order; it can occur even when all individual memory accesses are atomic.

The following lost-update timeline illustrates why a plain increment is unsafe; it is not a full specification of undefined behavior.

```mermaid
sequenceDiagram
    participant A as Worker A
    participant X as counter = 100
    participant B as Worker B
    A->>X: Read 100
    X-->>A: 100
    B->>X: Read 100
    X-->>B: 100
    A->>A: Calculate 101
    B->>B: Calculate 101
    A->>X: Store 101
    B->>X: Store 101
    Note over X: Illustrative lost update: 101 instead of 102
```

In `race`, two threads each perform one million increments on a shared ordinary `int`:

```cpp
void increment_counter(int& counter)
{
    for (int i = 0; i < ITERATIONS; ++i) {
        ++counter;
    }
}
```

The arithmetic target is 2,000,000. An unsafe run may appear correct, produce a lower value or behave differently under different scheduling/optimization. There is **no guaranteed numerical result** because the program has a data race. Joining both workers after the loop does not serialize their preceding accesses to each other. This intentionally unsafe mode is for demonstration, not production, and must not be treated as a valid numerical CI test. `volatile` is not a substitute for atomicity or synchronization.

## 6. Mutex and lock management

A mutex provides mutual exclusion and synchronization between cooperating threads. It does not automatically attach itself to a variable; the application establishes an invariant that every conflicting access to protected data uses the same mutex.

```mermaid
sequenceDiagram
    participant A as Worker A
    participant M as Shared mutex
    participant B as Worker B
    A->>M: lock()
    M-->>A: Acquired
    B->>M: lock()
    Note over B: Wait if unavailable
    A->>A: Critical section: ++counter
    A->>M: unlock()
    M-->>B: B can acquire when scheduled
    B->>B: Critical section: ++counter
    B->>M: unlock()
```

| Mutex method | Return / meaning |
|---|---|
| `lock()` | `void`; acquires the mutex or blocks until it can. Errors may throw. |
| `try_lock()` | `bool`; make a nonblocking acquisition attempt; failure is allowed even if no other owner is observed. |
| `unlock()` | `void`; release a lock owned by the calling thread. |
| `native_handle()` | Implementation-specific native mutex handle. |

Do not unlock a mutex owned by another thread. Do not re-lock a nonrecursive mutex already owned by the caller. Scheduling and acquisition fairness are not guaranteed.

### RAII: lock_guard

```cpp
void increment_safe(int& counter, std::mutex& mtx)
{
    for (int i = 0; i < ITERATIONS; ++i) {
        std::lock_guard<std::mutex> lock(mtx);
        ++counter;
    }
}
```

The constructor acquires the mutex, and the destructor releases it on leaving the scope (including normal return and exception unwinding). Each iteration owns the lock only around its increment. This prevents forgetting an explicit unlock on early exits. The test uses one shared mutex and counter, passes both by reference, joins both workers and checks the total against 2,000,000.

**Captured result:** `Expected: 2000000`, `Actual: 2000000`. This validates the observed run; the synchronization design, rather than a single matching output, establishes correctness of the protected increment.

### unique_lock: flexible ownership

```mermaid
flowchart TD
    A["Construct unique_lock with defer_lock"] --> B["Associated, not owning"]
    B --> C{"try_lock succeeds?"}
    C -- Yes --> D["Owns mutex"]
    C -- No --> E["lock: block if unavailable"]
    E --> D
    D --> F["unlock: associated, not owning"]
    F --> E
    D --> G["Destructor unlocks"]
    F --> H["Destructor does not unlock"]
```

| Constructor | Behavior |
|---|---|
| `unique_lock(mtx)` | Acquire now; block if unavailable. |
| `unique_lock(mtx, std::defer_lock)` | Associate without acquiring. |
| `unique_lock(mtx, std::try_to_lock)` | Attempt acquisition immediately without blocking. |
| `unique_lock(mtx, std::adopt_lock)` | Adopt an already-owned mutex; valid only if this thread owns it. |

| Method | Behavior |
|---|---|
| `lock()` / `try_lock()` | Acquire, blocking or nonblocking respectively. |
| `unlock()` | Explicitly release ownership while retaining mutex association. |
| `owns_lock()` / conversion to bool | Test whether the wrapper owns the mutex. |
| `mutex()` | Return pointer to its associated mutex, or null. |
| `release()` | Disassociate **without unlocking**. Caller must manage any outstanding ownership; not a routine replacement for unlock. |
| Destructor | Unlock only if the wrapper still owns the mutex. |
| Timed methods | `try_lock_for()`, `try_lock_until()` require a compatible timed mutex, not plain `std::mutex`. |

`run_unique_lock()` holds the mutex in main. The worker constructs its lock with `std::defer_lock`, attempts `try_lock()`, and if it fails calls `lock()`. Main waits for Enter, releases ownership, and joins the worker. The worker should reach the critical section only after acquiring the mutex.

```mermaid
sequenceDiagram
    participant M as Main
    participant X as Mutex
    participant W as Worker
    M->>X: lock
    W->>X: try_lock
    X-->>W: false
    W->>X: lock (wait)
    Note over M: Wait for Enter
    M->>X: unlock
    X-->>W: Acquisition succeeds
    W->>W: Work
    W->>X: RAII unlock
    M->>M: join completes
```

## 7. Atomic operations and memory ordering

`std::atomic<T>` provides atomic operations on a suitable object. For simple counters or state flags, this avoids an application-managed mutex around each individual operation. It does not imply every type is implemented without internal locks, nor does it make a compound algorithm atomic automatically.

| Interface | Meaning |
|---|---|
| `load(order)` | Atomic read of value. |
| `store(value, order)` | Atomic write. |
| `fetch_add(n, order)` / `fetch_sub(n, order)` | Atomic read-modify-write; return previous value. |
| `exchange(value, order)` | Atomically replace and return previous value. |
| `compare_exchange_strong(expected, desired, ...)` | Replace if current equals expected; return success; on failure update expected. |
| `compare_exchange_weak(expected, desired, ...)` | Similar, but may fail spuriously; often used in retry loops. |
| `is_lock_free()` | Query whether operations on this object are lock-free. |
| `std::atomic<T>::is_always_lock_free` | Compile-time property for the type on the target implementation. |

### Atomic increment

```mermaid
flowchart LR
    A["Worker A: fetch_add(1)"] --> X["Atomic counter<br>serialized modification order"]
    B["Worker B: fetch_add(1)"] --> X
    X --> J["Join both workers"]
    J --> R["load(): expected 2,000,000"]
```

```cpp
void increment_atomic(std::atomic<int>& counter)
{
    for (int i = 0; i < ITERATIONS; ++i) {
        counter.fetch_add(1);
    }
}
```

After joining both workers, main reads the counter with `load()` and reports `is_lock_free()`. The expected counter is 2,000,000; the lock-free result must be measured on the target, not assumed. On a typical AArch64 implementation common integral atomics can be lock-free, but that is not a language guarantee.

Avoid splitting an intended read-modify-write into independent atomic operations:

```cpp
// All individual accesses are atomic, but the compound increment
// can still lose updates when several threads execute it.
int current = counter.load();
counter.store(current + 1);

// Correct atomic increment:
counter.fetch_add(1);
```

### Memory ordering

Atomicity concerns the operation on a particular object. Memory ordering governs relations between accesses to that object and other memory accesses before or after it.

| C++17 memory order | Role / typical use |
|---|---|
| `std::memory_order_relaxed` | Atomicity and per-object modification order, without publication ordering for other data. Useful for independent counters. |
| `std::memory_order_release` | Publish preceding writes through a release store or RMW. |
| `std::memory_order_acquire` | Synchronize with a suitable release when reading its value (or release sequence); subsequent accesses can safely use published data. |
| `std::memory_order_acq_rel` | Acquire and release in the same RMW operation. |
| `std::memory_order_seq_cst` | Default; adds a single total order of sequentially consistent operations, with applicable acquire/release semantics. |
| `std::memory_order_consume` | Dependency-based ordering in C++17; excluded from this lab's implementation. |

Use orders supported by the particular operation. For example, load does not accept release or acq_rel; store does not accept acquire or acq_rel. Prefer the default until the weaker ordering has a proven purpose.

```mermaid
sequenceDiagram
    participant S as Sensor / writer
    participant D as Ordinary temperature
    participant F as Atomic ready flag
    participant C as Control / reader
    S->>D: temperature = 28
    S->>F: store(true, release)
    C->>F: load(acquire)
    F-->>C: true from release write
    C->>D: Read temperature
    D-->>C: 28
    Note over S,C: Happens-before through release/acquire
```

```cpp
// One-time publication; no later concurrent write to temperature.
int temperature = 0;
std::atomic<bool> ready{false};

// Writer:
temperature = 28;
ready.store(true, std::memory_order_release);

// Reader:
if (ready.load(std::memory_order_acquire)) {
    // Safely read the published temperature.
    std::cout << temperature;
}
```

An acquire load does not wait for the flag to change; it returns the loaded value. Relaxed ordering is sufficient for independent statistics such as a counter read after successful joins, but using a relaxed flag alone to publish ordinary non-atomic data does not establish the required synchronization. A repeated handoff needs an additional protocol to prevent overwriting a sample while a reader is using it. This one-shot illustration was studied conceptually, not presented as a separate runnable mode.

## 8. Condition variables

A condition variable enables event-driven waiting. In a polling loop, a thread periodically wakes to inspect a flag; a CV lets it sleep until notification or another wakeup, then evaluate the protected predicate.

```mermaid
flowchart LR
    subgraph Polling["Polling"]
        P1["Check flag"] --> P2{"Ready?"}
        P2 -- No --> P3["Sleep for interval"]
        P3 --> P1
        P2 -- Yes --> P4["Process data"]
    end
    subgraph Event["Condition variable"]
        C1["Check predicate with lock"] --> C2{"Ready?"}
        C2 -- No --> C3["Release mutex and block"]
        C3 --> C4["Notification / wakeup"]
        C4 --> C1
        C2 -- Yes --> C5["Process data"]
    end
```

Three cooperating elements:

- **Mutex:** protects both the condition and the associated data.
- **Condition variable:** manages waiting and notification; it is not a data container.
- **Predicate:** determines whether the waiting thread can proceed. In the demo it is `data.ready`.

### API reference

| Function | Behavior |
|---|---|
| `wait(lock)` | Releases mutex and blocks atomically with respect to waiting; on wake reacquires mutex. Subject to spurious wakeups. |
| `wait(lock, predicate)` | Tests predicate while owning mutex; waits and retries while false. Returns only when predicate true. |
| `wait_for(lock, duration)` | Relative timed wait; returns `std::cv_status`. |
| `wait_for(lock, duration, predicate)` | Relative timed wait; returns bool indicating whether predicate is true at completion. |
| `wait_until(lock, deadline, predicate)` | Same concept using an absolute deadline. |
| `notify_one()` | Unblocks one currently waiting thread if there is one. |
| `notify_all()` | Unblocks all currently waiting threads. |

A timed wait may finish later than the nominal duration because it must reacquire the mutex and be scheduled. A notification is not stored as a permanent event. The predicate is persistent shared state; it prevents missing a state change that occurred before a worker began waiting and prevents progress on a spurious wakeup. Waiting threads on a given `std::condition_variable` must use the same mutex.

### Shared state and worker

```cpp
struct SharedData {
    std::mutex mtx;
    std::condition_variable cv;
    bool ready = false;
    int temperature = 0;
};

void wait_for_data(SharedData& data, int id)
{
    std::unique_lock<std::mutex> lock(data.mtx);

    std::printf("Worker %d: Waiting...\n", id);

    data.cv.wait(lock, [&data]() {
        return data.ready;
    });

    const int temperature = data.temperature;
    lock.unlock();

    std::printf("Worker %d: Temperature = %d\n", id, temperature);
}

void set_temperature(SharedData& data, int value)
{
    std::lock_guard<std::mutex> lock(data.mtx);
    data.temperature = value;
    data.ready = true;
}
```

`[&data]` captures the existing shared object by reference. `()` declares no arguments. `return data.ready;` is the Boolean condition; the library evaluates it in the waiting thread, initially and after reacquisition on wakeup. Logically the predicate overload behaves like:

```cpp
while (!data.ready) {
    data.cv.wait(lock);
}
```

The publisher explicitly changes `ready` while holding the shared mutex. It then calls notify. Notification does not itself change the flag, transfer the lock, or guarantee that the worker runs immediately.

```mermaid
sequenceDiagram
    participant M as Main / publisher
    participant X as Mutex and state
    participant W as Worker / receiver
    W->>X: Acquire unique_lock
    W->>W: Predicate: ready false
    W->>X: wait atomically releases mutex and blocks
    M->>X: Acquire lock_guard
    M->>X: temperature = 28; ready = true
    M->>X: Release at end of scope
    M->>W: notify_one()
    W->>X: Reacquire mutex
    W->>W: Predicate now true
    W->>X: Copy temperature
    W->>X: Unlock
    W->>W: Use local copy
    M->>M: join()
```

Why `unique_lock`? The CV must release the mutex during the blocked wait and restore ownership before testing or accessing state. `lock_guard` owns its lock for its entire scope and does not offer that control. The CV manages the wait; the lock wrapper manages mutex ownership. A plain bool suffices because all accesses to it and the temperature are protected by the same mutex.

### Test modes

- `condition`: one worker; main publishes 28 after Enter and calls `notify_one()`.
- `condall`: two workers; main publishes 30 and calls `notify_all()`; both read the same protected sample (not a work-distribution queue).
- `condtimeout`: main waits for a state change for five seconds without a publisher; the predicate version of `wait_for` returns false and the application reports the expected timeout.

For the first two tests run the wait-channel command before pressing Enter. The expected wait for the worker(s) is futex-related on this Linux implementation; inspect actual state rather than requiring a particular symbol on all platforms.

## 9. Producer–consumer architecture

The single-slot sample in the CV experiment is useful for publication, but multiple pending samples need a container. A producer–consumer queue separates data acquisition from processing rate. In a robot, the producer may read a sensor while a consumer performs control, filtering, logging or network transmission.

```mermaid
flowchart LR
    S["Producer<br>sample generator"] -->|"Push under shared mutex"| Q["FIFO queue<br>26, 27, 28, ..."]
    Q -->|"Front + pop under shared mutex"| C["Consumer<br>local sample"]
    S -. "notify_one after push" .-> N["Condition variable"]
    N -. "Wake waiting consumer" .-> C
    C --> P["Process outside lock"]
    S -. "finished = true + notify_all" .-> N
```

### Queue and shared state

```cpp
struct DataQueue {
    std::queue<int> queue;
    std::mutex mtx;
    std::condition_variable cv;
    bool finished = false;
};
```

The `std::queue` adapter is FIFO: `push(value)` inserts at the back, `front()` accesses the oldest element, `pop()` removes it (returns no value), `empty()` checks for elements and `size()` reports occupancy. Never use `front()` or `pop()` on an empty queue. The adapter is not a concurrent container; guard all conflicting accesses and compound check/read/pop operations with one mutex.

### Producer

```cpp
void producer(DataQueue& data)
{
    for (int i = 1; i <= 5; ++i) {
        const int value = 25 + i;
        {
            std::lock_guard<std::mutex> lock(data.mtx);
            data.queue.push(value);
        }
        std::printf("Producer: %d\n", value);
        data.cv.notify_one();
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    {
        std::lock_guard<std::mutex> lock(data.mtx);
        data.finished = true;
    }
    data.cv.notify_all();
}
```

### Consumer

```cpp
void consumer(DataQueue& data)
{
    while (true) {
        std::unique_lock<std::mutex> lock(data.mtx);
        data.cv.wait(lock, [&data]() {
            return !data.queue.empty() || data.finished;
        });

        if (data.queue.empty() && data.finished) {
            break;
        }

        const int value = data.queue.front();
        data.queue.pop();
        lock.unlock();

        std::printf("Consumer: %d\n", value);
    }
    std::puts("Consumer finished");
}
```

```mermaid
flowchart TD
    A["Consumer acquires queue mutex"] --> B{"Queue not empty OR producer finished?"}
    B -- No --> W["Wait: release mutex"]
    W --> N["Wake and reacquire mutex"]
    N --> B
    B -- Yes --> C{"Queue empty AND finished?"}
    C -- Yes --> F["Exit loop, RAII unlock, thread returns"]
    C -- No --> D["Copy front and pop while protected"]
    D --> E["Unlock and process local value"]
    E --> A
```

| Queue condition | Consumer action |
|---|---|
| Empty, producer active | Block on CV, no continuous polling. |
| Not empty, producer active or finished | Remove next sample, release mutex, process. |
| Empty and producer finished | Exit normally. |

Main starts `producer` and `consumer` with references to the same DataQueue, then joins both. The `finished` flag distinguishes temporary emptiness from end-of-stream, and the final notification ensures a consumer sleeping on an empty queue can exit. Reading and removing one item under the same lock avoids races with other consumers. Slow processing and sleeps are outside the queue lock.

Expected behavior: values 26 through 30 are consumed in FIFO order and neither thread is left blocked after the producer completes. Individual logging lines may interleave differently. This demo has one producer, one consumer, and an **unbounded queue**; a production system requires an explicit capacity, backpressure or drop policy, error handling, timestamps, and shutdown semantics (drain or discard).

## 10. Deadlock and avoidance

A deadlock occurs when threads cannot make progress because of a circular dependency. The classic multiple-resource conditions are mutual exclusion, hold-and-wait, no forced preemption, and circular wait. A sleeping thread is not necessarily deadlocked; inspect dependency ownership and whether another thread can release the resource.

### Opposite acquisition order

```mermaid
flowchart LR
    A["Thread A"] -->|"Owns"| M1["Mutex 1"]
    B["Thread B"] -->|"Owns"| M2["Mutex 2"]
    A -. "Waits for" .-> M2
    B -. "Waits for" .-> M1
```

Both threads hold one mutex and wait for the other. The main thread is waiting for their completion. With no intervention, neither worker can release its first lock because its critical section cannot reach the end.

The `deadlock` exercise deliberately creates this condition: both workers acquire their different first mutexes, increment a shared atomic rendezvous counter, and wait until both first locks are acquired. They then attempt to lock their opposite second mutex. The short polling sleep is solely to arrange the demonstration; not a production synchronization design. The test must run with the script's bounded timeout, and a timeout is the expected outcome rather than a success exit of the application.

### Prevention

| Technique | Effect |
|---|---|
| Global lock acquisition order | Remove circular dependency between those locks. |
| `std::scoped_lock lock(mtx1, mtx2)` | Acquire the given mutexes using a deadlock-avoidance algorithm and manage release with RAII. |
| `std::lock` plus correct RAII adoption | Deadlock-avoiding multi-lock acquisition with explicit ownership management. |
| `try_lock` with release/retry or alternative behavior | Break hold-and-wait when designed correctly; avoid indefinite busy retry. |
| Minimize critical sections | Avoid slow blocking I/O or unnecessary waits while holding locks. |
| Release locks before joining dependent workers | A worker cannot finish if it needs a mutex held by the joining thread. |

```mermaid
flowchart TD
    A["std::scoped_lock(mtx1, mtx2)"] --> B["Deadlock-avoiding acquisition<br>as if std::lock"]
    B --> C{"All requested mutexes acquired?"}
    C -- Not yet --> D["Retry / release partial ownership<br>as required by implementation"]
    D --> B
    C -- Yes --> E["Execute protected operations"]
    E --> F["End scope: unlock owned mutexes"]
```

The diagram represents the conceptual strategy; the exact sequence of lock, try_lock and unlock operations used by `std::lock` is implementation-defined/unspecified by the algorithm contract. It does not guarantee instantaneous acquisition, fairness or prevention of unrelated lock cycles.

```cpp
void scoped_worker(std::mutex& first, std::mutex& second, int id)
{
    std::scoped_lock lock(first, second);
    std::printf("Worker %d: Both mutexes acquired\n", id);
    std::this_thread::sleep_for(std::chrono::seconds(1));
    std::printf("Worker %d: Releasing mutexes\n", id);
}
```

Main starts two workers using reversed arguments for the same pair, then joins. The holding delay is an educational visibility aid, not a recommendation to sleep while holding production locks. `std::scoped_lock` has no manual unlock method; do not pass the same nonrecursive mutex twice, or pass a mutex the caller already owns unless using the appropriate supported adoption protocol.

### Compare wrappers

| Capability | lock_guard | unique_lock | scoped_lock (C++17) |
|---|---|---|---|
| RAII release | Yes | Yes, if owning | Yes |
| Number of mutexes per wrapper | One | One | Zero or more |
| Explicit unlock/relock | No | Yes | No |
| Deferred/nonblocking acquisition option | No ordinary defer option | Yes | No ordinary defer option |
| Direct `condition_variable::wait` compatibility | No | Yes, `unique_lock<std::mutex>` | No |
| Joint deadlock-avoiding acquisition | No | Not alone | Yes for passed mutex set |

## 11. Graceful thread shutdown

The final exercise combines Lab 08's synchronous signal acceptance with C++ thread lifecycle management. The main thread becomes an application manager: create periodic workers, wait for a shutdown request, publish stopping state, wake all waiters and join before destroying shared objects.

### Signal handling in a multithreaded process

The process has shared signal dispositions, but every thread owns a signal mask. A newly created POSIX thread inherits a copy of its creator's mask. To receive process-directed SIGINT/SIGTERM synchronously, block them in main **before** creating workers, and use `sigwait()` in main. Workers inherit the block and do not receive the signals by the ordinary asynchronous delivery route.

```mermaid
flowchart TB
    B["Main: pthread_sigmask SIG_BLOCK<br>SIGINT and SIGTERM"] --> S["Create Sensor and Network workers<br>Both inherit blocked mask"]
    S --> W["Main waits in sigwait"]
    U["Ctrl+C or kill -TERM PID"] --> K["Linux: signal pending / synchronous waiter"]
    K --> W
    W --> A["sigwait accepts selected signal<br>returns signal number via pointer"]
    A --> R["Main: set stop flag under mutex"]
    R --> N["notify_all"]
    N --> T1["Sensor exits wait and finishes"]
    N --> T2["Network exits wait and finishes"]
    T1 --> J["Join both workers"]
    T2 --> J
    J --> E["Destroy resources and return from main"]
```

Blocking a signal prevents its ordinary delivery; it does not erase the signal. A blocked process-directed signal can become pending and be accepted by `sigwait`. Signal acceptance consumes one pending signal and returns its number without unblocking it. This example expects process-directed signals (such as `kill -TERM <pid>` or terminal SIGINT), not a signal specifically directed at a different worker's TID.

| API | Parameters / result |
|---|---|
| `sigemptyset(sigset_t* set)` | Initialize an empty set; returns 0 or -1 on error. |
| `sigaddset(sigset_t* set, int sig)` | Insert a signal number; returns 0 or -1 on error. |
| `pthread_sigmask(int how, const sigset_t* set, sigset_t* oldset)` | Modify calling thread mask. `SIG_BLOCK` adds signals to the mask; `SIG_UNBLOCK` removes them; `SIG_SETMASK` replaces it. Returns 0 or error number directly. |
| `sigwait(const sigset_t* set, int* sig)` | Wait synchronously for one signal in the set and report its number via output pointer. Returns 0 or error number directly. |
| `getpid()` | Process ID for controlled external signal delivery. |
| `kill(pid, signo)` / shell `kill -TERM PID` | Send a signal to a specific process; use the actual PID. |

Check error numbers returned directly by pthread_sigmask and sigwait using `std::strerror(rc)`, not `perror` based solely on errno. The blocked mask remains in place until the standalone shutdown mode exits; a reusable component would need a deliberate signal-mask ownership/restoration policy.

### Shared stop state and wake all

```cpp
struct ShutdownState {
    std::mutex mtx;
    std::condition_variable cv;
    bool stop = false;
};

void request_stop(ShutdownState& state)
{
    {
        std::lock_guard<std::mutex> lock(state.mtx);
        state.stop = true;
    }
    state.cv.notify_all();
}
```

This is normal thread context, not an asynchronous signal handler. Locking a mutex, printing via C++ streams or calling a condition variable from an asynchronous signal handler is **not** a safe design. Synchronous signal acceptance avoids that restriction; main can carry out the ordinary shutdown protocol itself.

### Periodic workers with interruptible waits

```cpp
void shutdown_worker(ShutdownState& state, const char* name,
                     std::chrono::milliseconds period)
{
    std::unique_lock<std::mutex> lock(state.mtx);

    while (!state.stop) {
        const bool stopping = state.cv.wait_for(
            lock, period, [&state]() {
                return state.stop;
            });

        if (stopping) {
            break;
        }

        lock.unlock();
        std::printf("%s: Working...\n", name);
        lock.lock();
    }

    lock.unlock();
    std::printf("%s: Stopped\n", name);
}
```

```mermaid
flowchart TD
    A["Acquire unique_lock"] --> S{"Stop requested?"}
    S -- Yes --> E["Release mutex, return"]
    S -- No --> W["wait_for(period, stop predicate)<br>release mutex and block"]
    W --> R{"Predicate true after wake?"}
    R -- Yes --> E
    R -- No / period elapsed --> P["Release mutex; perform one work cycle"]
    P --> L["Reacquire mutex"]
    L --> S
```

Unlike a fixed `sleep_for`, an interruptible CV wait can be shortened by a notification with `stop = true`. Sensor uses a one-second period; Network uses two seconds. The code simulates work using a print instead of real device or network I/O. It does not hold the shared mutex during work. A cycle already admitted just before a stop request may finish after the request; the worker then sees stop on reacquisition. Real I/O must use bounded timeouts or cancellation-aware interfaces so that join cannot wait indefinitely.

### Main application manager

1. Build a signal set containing SIGINT and SIGTERM.
2. Block that set in the calling thread using pthread_sigmask.
3. Construct shared stop state and default-constructed (nonjoinable) Sensor and Network handles.
4. In the try block, create the workers with periods of 1000 ms and 2000 ms, passing shared state by reference.
5. Print the current PID, then call sigwait. The main thread sleeps; periodic workers continue.
6. On a signal, or an error from sigwait/thread creation, call request_stop. Record failure for errors rather than treating them as a successful signal.
7. Call join on each joinable handle. If only the first worker was created successfully, still request stop and join it.
8. Return 0 for normal signal-triggered shutdown, 1 for an error. Shared state is destroyed only after the workers exit.

```mermaid
sequenceDiagram
    participant O as User or OS
    participant M as Main / manager
    participant S as Sensor
    participant N as Network
    M->>M: Block SIGINT and SIGTERM
    M->>S: Create, inherit mask
    M->>N: Create, inherit mask
    par Main
        M->>M: sigwait
    and Sensor
        S->>S: Timed CV waits and work
    and Network
        N->>N: Timed CV waits and work
    end
    O->>M: SIGINT or SIGTERM via kernel
    M->>M: sigwait returns; lock, stop = true, unlock
    M-->>S: notify_all via shared CV
    M-->>N: notify_all via shared CV
    S->>S: Check stop, finish work and return
    N->>N: Check stop, finish work and return
    M->>M: join both workers
    M->>M: Return normal exit code
```

### Shutdown tests

Run `run.bat shutdown`, allow both workers to run, then press Ctrl+C in the interactive SSH terminal. For a separate SIGTERM test, start again, use `ps -C app -o pid,args` in a second Debian terminal to identify the exact `app shutdown` process, then send `kill -TERM PID` (replace PID with the observed number). The expected output includes received signal 2 or 15, both stop messages (order can differ), and `Graceful shutdown completed`. After the batch exits, `echo %errorlevel%` should give 0 on normal shutdown. These are expected acceptance checks, not claimed observed logs.

## 12. Verification, design rules and limitations

See [result.txt](result.txt) for the complete test matrix, captured output and reproducible expected scenarios. In particular, a terminal screenshot showing thread IDs/wait channels and the mutex counter are actual evidence. Discussion completion or example output does not establish that all other modes were run successfully.

### What to use when

| Need | Primitive / pattern |
|---|---|
| Create concurrent application work | `std::thread` |
| Wait before destroying borrowed state | `join()` |
| Update independent numeric counter/state flag | `std::atomic` |
| Protect an invariant across multiple data accesses | Shared mutex with RAII lock |
| Lock a simple critical section | `lock_guard` |
| Release/reacquire around a wait | `unique_lock` |
| Acquire several mutexes together | `scoped_lock` or common acquisition order |
| Wait until a state predicate holds | `condition_variable` + protected predicate |
| Transfer stream of samples | Synchronized queue + completion/stop protocol |
| Stop a multi-worker application | Block/accept signals, set stop state, notify all, join |

### Engineering considerations

- Maintain explicit ownership and lifetime of resources passed to workers. Default to joinable, cooperatively stopped workers for long-lived application tasks.
- Share a single mutex for the same invariant; protect the entire read/modify/write transaction, not merely individual statements.
- Make condition variables wait on predicates. Change the shared predicate while holding the mutex; notify after change. Do not assume notification order equals execution order.
- Treat simulated delays as illustrative; standard scheduling and CV waits are not hard real-time guarantees. QEMU measurements do not establish physical-target latency or performance.
- Do not benchmark mutex vs atomic using these uncontrolled tests. Atomic is not guaranteed to be lock-free for every type. Use a deliberate workload and measurements for performance evaluation.
- Keep simulated I/O outside critical sections. In real applications, bound blocking operations and implement cancellation, queue capacity and failure policy.
- The race and deadlock modes are intentionally faulty experiments. Do not run the former as an assertion of correctness or the latter without a time bound. Runtime data race detection (e.g., ThreadSanitizer in an appropriate separate debug environment) and stress tests are additional verification, not performed here.
- The shutdown mode handles first process-directed SIGINT/SIGTERM cooperatively and does not use an async signal handler. Repeated-signal/escalation policy, reusable signal-mask ownership and external-service timeouts are outside the exercise.
- CI integration should build the ARM64 executable with `-std=c++17 -Wall -Wextra -Werror -g -pthread`, and verify its ELF machine is AArch64. A cross-compilation check does not prove timing, signal, QEMU or physical hardware behavior. The CI change is a subsequent repository step; this README does not assert that it has been merged or passed.

## 13. References

C++ reference library (APIs and semantics):

- [std::thread](https://en.cppreference.com/w/cpp/thread/thread)
- [std::thread::join](https://en.cppreference.com/w/cpp/thread/thread/join), [detach](https://en.cppreference.com/w/cpp/thread/thread/detach), [joinable](https://en.cppreference.com/w/cpp/thread/thread/joinable), [destructor](https://en.cppreference.com/w/cpp/thread/thread/~thread)
- [std::mutex](https://en.cppreference.com/w/cpp/thread/mutex), [lock_guard](https://en.cppreference.com/w/cpp/thread/lock_guard), [unique_lock](https://en.cppreference.com/w/cpp/thread/unique_lock)
- [std::lock](https://en.cppreference.com/w/cpp/thread/lock), [scoped_lock](https://en.cppreference.com/w/cpp/thread/scoped_lock)
- [std::atomic](https://en.cppreference.com/w/cpp/atomic/atomic), [fetch_add](https://en.cppreference.com/w/cpp/atomic/atomic/fetch_add), [memory_order](https://en.cppreference.com/w/cpp/atomic/memory_order)
- [std::condition_variable](https://en.cppreference.com/w/cpp/thread/condition_variable), [wait](https://en.cppreference.com/w/cpp/thread/condition_variable/wait), [wait_for](https://en.cppreference.com/w/cpp/thread/condition_variable/wait_for), [notify_one](https://en.cppreference.com/w/cpp/thread/condition_variable/notify_one)
- [std::queue](https://en.cppreference.com/w/cpp/container/queue), [std::reference_wrapper](https://en.cppreference.com/w/cpp/utility/functional/reference_wrapper)

Linux and POSIX interfaces:

- [pthread_create(3)](https://man7.org/linux/man-pages/man3/pthread_create.3.html), [pthread_sigmask(3)](https://man7.org/linux/man-pages/man3/pthread_sigmask.3.html), [sigwait(3)](https://man7.org/linux/man-pages/man3/sigwait.3.html)
- [gettid(2)](https://man7.org/linux/man-pages/man2/gettid.2.html), [signal(7)](https://man7.org/linux/man-pages/man7/signal.7.html), [futex(7)](https://man7.org/linux/man-pages/man7/futex.7.html)
- [ps(1)](https://man7.org/linux/man-pages/man1/ps.1.html), [proc_pid_task(5)](https://man7.org/linux/man-pages/man5/proc_pid_task.5.html), [proc_pid_status(5)](https://man7.org/linux/man-pages/man5/proc_pid_status.5.html)
- [GCC link options: -pthread](https://gcc.gnu.org/onlinedocs/gcc/Link-Options.html)

---

**Next lab:** Interprocess Communication (IPC) — extending coordination from threads sharing one address space to separate Linux processes.
