# Operating System Abstraction Layer (OSAL)

## 1. Introduction

### 1.1 Purpose
The Operating System Abstraction Layer (OSAL) provides a portable interface to operating system services for the framework. It abstracts platform-specific OS functionality behind a common API, enabling F´ applications to run on multiple operating systems without modification to the source code.

### 1.2 Scope
This document describes the high-level architecture and design of the OSAL, including its abstraction patterns, supported features, and implementation strategy. It does not provide detailed API specifications or implementation details.


## 2. Core Services

Core services are those that directly wrap OS primitives and are implemented by each platform backend.  They form the foundation upon which derived and generic services are built.

### 2.1 Concurrency

| Service | Purpose |
|---|---|
| **Mutex** | Mutual-exclusion lock and RAII `ScopeLock` helper. |
| **CountingSemaphore** | Counting semaphore for resource counting and thread synchronization. |
| **Task** | Thread creation, joining, and lifecycle management including start/stop callbacks. Priority is platform-defined; `TASK_PRIORITY_DEFAULT` selects the platform default. The Posix backend additionally accepts `Os::Posix::Task::PosixTask::TASK_PRIORITY_NON_REALTIME` (FPP: `Os.Posix.TASK_PRIORITY_NON_REALTIME`) to run a task under the non-realtime `SCHED_OTHER` policy rather than `SCHED_RR`; see [Non-Realtime Tasks on POSIX](../../docs/user-manual/framework/run-multi-core.md#non-realtime-tasks-on-posix). |
| **Queue** | Inter-task message passing with configurable depth, priority support, and blocking modes. |

### 2.2 File system

| Service | Purpose |
|---|---|
| **File** | Open, read, write, seek, flush, and CRC computation on files. A project can choose that the Posix backend opens only regular files for reading; see [Reading Non-Regular Files on POSIX](#61-reading-non-regular-files-on-posix). |
| **Directory** | Open, iterate, and create directory entries. |
| **FileSystem** | Higher-level operations: remove, move/rename, copy, stat, query free space, and working-directory management. |

### 2.3 System Resources

| Service | Purpose |
|---|---|
| **RawTime** | Access to the system clock for measuring time intervals. |
| **Cpu** | CPU count and per-CPU usage statistics. |
| **Memory** | System memory usage statistics. |

### 2.4 Console

| Service | Purpose |
|---|---|
| **Console** | Write messages to the system console. |

## 3. Derived Services

Derived services are built on top of core services, providing higher-level abstractions that are implemented through the usage of core services.

| Service | Purpose | Core Services Used |
|---|---|---|
| **ConditionVariable** | Condition-variable signaling, paired with Mutex for producer/consumer patterns. | Mutex |
 |**ScopeLock** | RAII helper for automatically acquiring and releasing a Mutex within a specific scope. | Mutex |
| **IntervalTimer** | Lightweight start/stop timer for measuring elapsed microseconds. | RawTime |

## 4. Generic Services

Generic services are implemented in the `Os::Generic` namespace and are not tied to platform-specific functionalities. They provide utilities or abstractions that are not tied to any specific OS, but are related to OS-level operations and are therefore included in the `Os` module.

| Service | Purpose |
|---|---|
| **PriorityQueue** | Heap-based priority queue implementation |
| **LocklessPriorityQueue** | Lockless ISR-safe priority queue implementation |
| **FilePathUtils** | Textual path resolution (collapsing `.`/`..`/`//`), directory-containment checking, and base-name / directory-join helpers (`baseName`, `joinPath`). No filesystem access and no memory allocation; suitable for embedded targets. |
| **SandboxedFile** | Composition wrapper around `Os::File` that validates all paths on `open()` against a configured allowed directory, preventing path-traversal attacks. |


## 5. Implementation Architecture

### 5.1 Wrapper Pattern

Every OSAL _core service_ (e.g. File, Task, Mutex, etc.) follows a uniform three-layer pattern:

| Layer | Example | Description |
|---|---|---|
| User interface | [`Os::FileUserInterface`](../Interfaces/FileUserInterface.hpp) | A struct holding the types, enumerations and constants shared by the wrapper and the implementations (e.g. `Status`). |
| Interface | [`Os::FileInterface`](../Interfaces/FileInterface.hpp) | A pure-virtual base class, derived from the user interface, that defines the contract an implementation must meet. |
| Wrapper | [`Os::FileCommon<T>`](../File.hpp) | A class template, derived from the user interface, that holds the implementation `T` by value and forwards to it. `Os::File` is an alias of the wrapper instantiated on the selected implementation. Application code interacts exclusively with `Os::File`. |
| Implementation | [`Os::Posix::File::PosixFile`](../Posix/File.hpp) | A concrete class that implements the interface. This is what needs to be implemented to support a new OS on F Prime. |

This structure applies to every OSAL service: Console, ConditionVariable, CountingSemaphore, Cpu, Directory, File, FileSystem, Memory, Mutex, Queue, RawTime and Task. The wrapper adds the behavior common to all implementations (argument and state assertions, state tracking, convenience functions such as `Os::Mutex::lock()`), so implementations supply only the OS-specific operations.

The following diagram (simplified for brevity) illustrates the relationship between these layers for the File service. The same pattern applies to all other services. In `Os::File`, the OS functions (e.g. `open()`, `read()`, `close()`) are forwarded to `m_delegate`, a member of the selected implementation type.

```mermaid
classDiagram
    direction LR
    namespace Os {
        class FileUserInterface {
            +Status
        }
        class FileInterface {
            <<interface>>
            +read()
        }
        class FileCommon~T~ {
            -T m_delegate
            +read()
        }
        class PosixFile {
            +read()
        }
        class FreeRTOSFile {
            +read()
        }
    }

    FileUserInterface <|-- FileInterface
    FileUserInterface <|-- FileCommon~T~
    FileInterface <|--  PosixFile
    FileInterface <|--  FreeRTOSFile
    FileCommon~T~ *-- PosixFile : T selected in config/FileSelection.hpp
```

### 5.2 Compile-Time Selection

The implementation used by each service is selected at compile time:

1. Each service has its own configuration header, `config/<Service>Selection.hpp`, supplied by the chosen implementation, which includes the header defining the selected implementation `T` and names it `Os::Selected::<Service>`.
2. `Os/<Service>.hpp` includes that header and defines `Os::<Service>` as an alias of `Os::<Service>Common<Os::Selected::<Service>>`. The wrapper holds `T` by value; there is no factory function and no handle storage.
3. Calls from the wrapper to the implementation are calls on a known type: the compiler binds them directly, without virtual dispatch, and inlines the wrapper into its caller. The implementation functions are defined in their own source files, so inlining them as well requires link-time optimization.

Each implementation supplies the selection header that selects it (e.g. `Os/Posix/selection/MutexSelection.hpp`) as one of its `CONFIGURATION_HEADERS` in the build system. Choosing an implementation with `CHOOSES_IMPLEMENTATIONS` in a configuration module (platform or project; the last choice wins) links it and places its header at `config/<Service>Selection.hpp`. The compiled selection and the linked implementation are thus one choice. See [Implementations with Configuration Headers](../../docs/user-manual/build-system/cmake-implementations.md#implementations-with-configuration-headers).

The types shared by users and implementations of a service (`<Service>Handle`, `<Service>UserInterface`) are defined in `Os/Interfaces/<Service>UserInterface.hpp`, which includes no other service header. `Os/Interfaces/<Service>Interface.hpp` and the implementation headers build on it, so none of them includes `Os/<Service>.hpp`.

**Constraints:**

- **One selection per build**: `Os::<Service>` is a different type for each selection, so the selection is global to the build. Executables, deployments, and unit tests cannot choose an OSAL implementation of their own, and selection headers cannot be replaced with `CONFIGURATION_OVERRIDES`.
- **No circular dependencies**: an implementation header must not include the `Os/<Service>.hpp` of its own service. It may use other services (e.g. `Os::Generic::PriorityQueue` holds an `Os::Mutex`), provided their selected implementations do not depend back on it.
- **Paired services**: Mutex and ConditionVariable are supplied by one implementation module, and so are always chosen together.
- **Mutex and ConditionVariable** must be selected as a compatible pair: a condition variable implementation operates on the handle of the selected `Os::Mutex` (Posix casts it to its own handle type, and its selection header checks the pairing at compile time with a `static_assert`). `Os::ConditionVariableCommon` additionally requires that the same mutex is supplied on every call to `pend()`/`wait()`, returning `ERROR_DIFFERENT_MUTEX` otherwise.
- **RawTime** implementations must be copyable and constructible from a `RawTimeSource`.
- **Registries**: `Os::QueueRegistry` and `Os::TaskRegistry` track only wrappers of the selected implementation type.

**Testing:**

- A test of a specific implementation names its wrapper explicitly, e.g. `Os::MutexCommon<Os::Posix::Mutex::PosixMutex>`, independent of the selection.
- In unit test builds (`BUILD_UT`) each `Os/<Service>.hpp` wraps the selection in a test-only `Os::Ut::<Service>::Ut<Service>` implementation ([`Os/test/ut/implementations/`](../test/ut/implementations)). Each holds the implementation a non-test build would select (`Os::Selected::<Service>`) and routes every call, and its construction and destruction, through a test-only interceptor ([`Os/test/ut/interceptors/`](../test/ut/interceptors)) when a test installs one; otherwise calls go straight to the selected implementation. At most one interceptor per service may exist at a time, and it must be installed before, and destroyed after, any thread using that service runs.
- The interface tests (`Os/Stub/test/ut`) use such interceptors to check that each wrapper calls its implementation as expected.

## 6. OSAL Implementations

The following OSAL implementations are available in the core F´ repository:

| Backend | Location | Description |
|---|---|---|
| **Posix** | `Os/Posix/` | Full implementation using POSIX APIs (`pthread`, file I/O, `clock_gettime`, etc.).  Serves as the default for Linux, macOS, and other POSIX compliant systems. |
| **Stub** | `Os/Stub/` | No-op implementations that return `Status::NOT_SUPPORTED`. Useful while some implementations are not available to a platform. |

Additional OSAL implementations are available through platform support packages. For more information, see [Supported Platforms](../../docs/user-manual/framework/supported-platforms.md) or search for a platform support package in the [fprime-community](https://github.com/fprime-community) GitHub organization.

OSAL selection is made with `CHOOSES_IMPLEMENTATIONS` in the configuration modules of the platform and project; the CMake build system brings the module of each chosen implementation into the link and places its `config/<Service>Selection.hpp` header (see [Compile-Time Selection](#52-compile-time-selection)).

### 6.1 Reading Non-Regular Files on POSIX

By default the Posix `Os::File` implementation opens whatever a path names in `OPEN_READ` mode, including a FIFO or a device. Components open files named by commands and by received data, on threads that must keep running. Opening a FIFO that has no writer blocks until one appears, and a device such as `/dev/zero` never reports the end of the file, so a read-to-end loop such as `calculateCrc()` never finishes.

Whether such paths are opened is a decision of the project. A project that does not read a FIFO or a device through `Os::File` can refuse them:

```c++
#include <Os/Posix/File.hpp>

// During initialization, before a task that opens files is started
Os::Posix::File::PosixFile::setNonRegularRead(Os::Posix::File::PosixFile::NON_REGULAR_READ_REFUSED);
```

The option applies to every `Os::File` of the process that uses the Posix implementation. It is not protected against a concurrent open, so it is set once, during initialization. The default is `NON_REGULAR_READ_ALLOWED`, which makes no check. With `NON_REGULAR_READ_REFUSED`:

| Path names | `OPEN_READ` |
|---|---|
| Regular file, or a symbolic link to one | Opens |
| Directory | Opens; reads fail, as without the option |
| FIFO, character or block device | Refused with `INVALID_ARGUMENT`, without blocking; the file is left closed |
| Socket | Not opened; the system `open` fails without blocking and its mapped status is returned (`OTHER_ERROR` on Linux), as without the option |

The file is opened without blocking and its type is taken from the open descriptor, so a path that changes between a check and the open cannot bypass it. The write modes (`OPEN_WRITE`, `OPEN_SYNC_WRITE`, `OPEN_CREATE`, `OPEN_APPEND`) do not make this check. Other `Os::File` implementations define their own behavior for such paths.

The option has these limits:

- The refusal comes after the operating system has opened the path, so the open and the close still reach the FIFO or the device. A writer blocked opening a FIFO is released and then finds no reader (`EPIPE`, or `SIGPIPE`, on its first write), and a device driver still runs its open and release handlers.
- The check is of the file type only. Files of a pseudo file system, such as those under `/proc` and `/sys` on Linux, report as regular files, and a read of some of them (for example `/proc/kmsg`) can still block. A project keeps commanded paths away from them with the sandbox of the component.
- A project that chooses the option cannot read a FIFO or a device through `Os::File`; code that must do so uses the platform's interface directly.

## 7. Resources

- [How-To: Implement an OSAL](../../docs/how-to/integrate/implement-osal.md) — Step-by-step guide to implementing a new OSAL backend.
- [Posix OSAL implementation](https://github.com/nasa/fprime/tree/devel/Os/Posix) — Reference implementation for POSIX systems.
- [fprime-zephyr](https://github.com/fprime-community/fprime-zephyr) — OSAL implementation for Zephyr RTOS.
- [fprime-vxworks](https://github.com/fprime-community/fprime-vxworks) - OSAL implementation for VxWorks RTOS.
- [fprime-freertos](https://github.com/fprime-community/fprime-freertos/tree/main/FreeRTOS/Os) - OSAL implementation for FreeRTOS.
