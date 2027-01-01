# Drv::LinuxI2cDriver

## 1. Introduction

`Drv::LinuxI2cDriver` is a passive component.

The LinuxI2cDriver component provides a Linux-specific implementation of an I2C (Inter-Integrated Circuit) bus master driver. It implements the [`Drv.I2c`](../../Interfaces/I2c.fpp) interface, exposing guarded synchronous ports for writing to, reading from, and performing combined write/read transactions with I2C slave devices.

The component wraps the Linux userspace I2C device interface (`/dev/i2c-*`, via `ioctl` with `I2C_RDWR` and `read`/`write` system calls) to perform bus transactions on behalf of client components.

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| LINUX-I2C-COMP-001 | The LinuxI2cDriver component shall implement the Drv.I2c interface | inspection |
| LINUX-I2C-COMP-002 | The LinuxI2cDriver component shall support opening a Linux I2C device by device path | inspection |
| LINUX-I2C-COMP-003 | The LinuxI2cDriver component shall perform synchronous write transactions to a specified 7-bit slave address | inspection |
| LINUX-I2C-COMP-004 | The LinuxI2cDriver component shall perform synchronous read transactions from a specified 7-bit slave address | inspection |
| LINUX-I2C-COMP-005 | The LinuxI2cDriver component shall perform combined write/read transactions without releasing the bus between the write and the read | inspection |
| LINUX-I2C-COMP-006 | The LinuxI2cDriver component shall return an `I2cStatus` value indicating the result of each transaction | inspection |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

The LinuxI2cDriver is a passive component. All operations execute synchronously on the caller's thread; the `Drv.I2c` interface ports are guarded, so concurrent transactions from multiple callers are serialized by the component's mutex.

### 3.1. Component Diagram

![Component Drv.LinuxI2cDriver](img/LinuxI2cDriver.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `write` | `guarded input` | `Drv.I2c` | Write the contents of a buffer to a slave device | LINUX-I2C-COMP-001, LINUX-I2C-COMP-003, LINUX-I2C-COMP-006 |
| `read` | `guarded input` | `Drv.I2c` | Read from a slave device into a buffer | LINUX-I2C-COMP-001, LINUX-I2C-COMP-004, LINUX-I2C-COMP-006 |
| `writeRead` | `guarded input` | `Drv.I2cWriteRead` | Write then read in a single bus transaction | LINUX-I2C-COMP-001, LINUX-I2C-COMP-005, LINUX-I2C-COMP-006 |

### 3.3. State

State is held in the member variables declared in [`LinuxI2cDriver.hpp`](../LinuxI2cDriver.hpp).

### 3.4. Configuration and Setup

The device is opened with the setup function `open`:

```cpp
bool open(const char* device);
```

The setup behavior traces to the requirements as follows:

| Setup item | Behavior | Requirements |
|---|---|---|
| `open()` `device` | Opens the I2C device at the given path | LINUX-I2C-COMP-002 |

### 3.5. Port Handlers

#### Transaction Handling

1. Each handler validates that the device file descriptor is open, returning `I2cStatus::I2C_OPEN_ERR` otherwise.
2. `write` and `read` handlers select the slave address with `ioctl(I2C_SLAVE)` (failure yields `I2C_ADDRESS_ERR`) and issue `write()`/`read()` system calls sized by the provided `Fw::Buffer` (failures yield `I2C_WRITE_ERR`/`I2C_READ_ERR`).
3. The `writeRead` handler issues a combined transaction via `ioctl(I2C_RDWR)`, so the write and read occur back-to-back with a repeated start condition. This is required by devices that lose register-pointer state if the bus is released between the address write and the data read. Because the combined transaction reports a single result, failures are reported as `I2C_OTHER_ERR`.

### 3.6. Stub Implementation

A stub implementation (`LinuxI2cDriverStub.cpp`) is provided for platforms without Linux I2C support; its `open()` returns `true` and every transaction returns `I2C_OK` without touching the device or the read buffer. The build selects the real or stub implementation based on the target platform.

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

This component has no telemetry.

### 4.4. Events

This component has no events.

## 5. Example Uses

The typical usage pattern is:

1. **Instantiate** the component in the topology.
2. **Open the device** by calling `open("/dev/i2c-<N>")` from topology setup code before any transactions are performed. `open` returns `false` on failure.
3. **Perform transactions** by invoking the `write`, `read`, or `writeRead` ports with the slave address and data buffer(s).

```cpp
// Topology configuration example
i2cDriver.open("/dev/i2c-1");
```

Note that the caller owns the buffers passed to each port; the driver does not retain or deallocate them.

The following diagram shows the device being opened, a `write` transaction and a combined `writeRead` transaction.

```mermaid
sequenceDiagram
    participant Setup as Topology setup
    participant Client as Client component
    participant Driver as LinuxI2cDriver
    participant Dev as Linux I2C device
    Setup->>Driver: open(device)
    Driver->>Dev: open(device, O_RDWR)
    Driver-->>Setup: true when the device opened
    Client->>Driver: write(addr, serBuffer)
    Driver->>Dev: ioctl(I2C_SLAVE, addr)
    Driver->>Dev: write(serBuffer)
    Driver-->>Client: I2cStatus
    Client->>Driver: writeRead(addr, writeBuffer, readBuffer)
    Driver->>Dev: ioctl(I2C_RDWR) with one write and one read message
    Driver-->>Client: I2cStatus
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

## Change Log

| Date | Description |
|---|---|
| 2026-08-10 | Initial SDD |

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Drv/LinuxI2cDriver/checks/index.html)
