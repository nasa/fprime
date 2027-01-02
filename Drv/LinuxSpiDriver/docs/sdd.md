# Drv::LinuxSpiDriver

## 1. Introduction

`Drv::LinuxSpiDriver` is a passive component.

The LinuxSpiDriver component provides a Linux-specific implementation of an SPI (Serial Peripheral Interface) bus master driver. It implements the [`Drv.Spi`](../../Interfaces/Spi.fpp) interface, exposing synchronous ports for performing full-duplex write/read transactions with SPI slave devices.

The component wraps the Linux userspace `spidev` interface (`/dev/spidev<device>.<select>`, via `ioctl` with `SPI_IOC_MESSAGE`) to perform bus transactions on behalf of client components.

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| LINUX-SPI-COMP-001 | The LinuxSpiDriver component shall implement the Drv.Spi interface | inspection |
| LINUX-SPI-COMP-002 | The LinuxSpiDriver component shall support opening a Linux spidev device by bus number and chip select | inspection |
| LINUX-SPI-COMP-003 | The LinuxSpiDriver component shall support configurable clock frequencies (1, 5, 10, 15, and 20 MHz) | inspection |
| LINUX-SPI-COMP-004 | The LinuxSpiDriver component shall support the four SPI clock polarity/phase modes | inspection |
| LINUX-SPI-COMP-005 | The LinuxSpiDriver component shall perform synchronous full-duplex write/read transactions | inspection |
| LINUX-SPI-COMP-006 | The LinuxSpiDriver component shall report open, configuration, and transfer errors via events | inspection |
| LINUX-SPI-COMP-007 | The LinuxSpiDriver component shall report the cumulative number of bytes transferred via telemetry | inspection |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

The LinuxSpiDriver is a passive component. All operations execute synchronously on the caller's thread. The primary `SpiWriteRead` port is guarded, so concurrent transactions from multiple callers are serialized by the component's mutex.

### 3.1. Component Diagram

![Component Drv.LinuxSpiDriver](img/LinuxSpiDriver.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `SpiWriteRead` | `guarded input` | `Drv.SpiWriteRead` | Full-duplex write/read transaction; returns `SpiStatus` | LINUX-SPI-COMP-001, LINUX-SPI-COMP-005 |
| `SpiReadWrite` | `sync input` | `Drv.SpiReadWrite` | DEPRECATED: same operation without a return value; use `SpiWriteRead` instead | LINUX-SPI-COMP-001, LINUX-SPI-COMP-005 |
| `Log` | `event` | `Fw.Log` | Send events | LINUX-SPI-COMP-006 |
| `LogText` | `text event` | `Fw.LogText` | Send text events | - |
| `Tlm` | `telemetry` | `Fw.Tlm` | Send telemetry | LINUX-SPI-COMP-007 |
| `Time` | `time get` | `Fw.Time` | Get time for events and telemetry | - |

### 3.3. State

State is held in the member variables declared in [`LinuxSpiDriverComponentImpl.hpp`](../LinuxSpiDriverComponentImpl.hpp).

### 3.4. Configuration and Setup

The device is opened and configured with the setup function `open`:

```cpp
bool open(FwIndexType device,
          FwIndexType select,
          SpiFrequency clock,
          SpiMode spiMode = SpiMode::SPI_MODE_CPOL_LOW_CPHA_LOW);
```

The setup behavior traces to the requirements as follows:

| Setup item | Behavior | Requirements |
|---|---|---|
| `open()` `device`, `select` | Opens the spidev device for the bus and chip select | LINUX-SPI-COMP-002 |
| `open()` `clock` | Sets the clock frequency from `SpiFrequency` | LINUX-SPI-COMP-003 |
| `open()` `spiMode` | Sets clock polarity and phase from `SpiMode` | LINUX-SPI-COMP-004 |

### 3.5. Port Handlers

#### Transaction Handling

1. The `open()` method opens `/dev/spidev<device>.<select>`, then configures the SPI mode (clock polarity/phase per the `SpiMode` enumeration), bits per word, and clock frequency (per the `SpiFrequency` enumeration) via `ioctl`. Each written setting is read back and any mismatch is reported with `SPI_ConfigMismatch`.
2. The `SpiWriteRead` handler performs a full-duplex transfer with `ioctl(SPI_IOC_MESSAGE)`: the write buffer is shifted out while the read buffer is filled, both sized by the provided `Fw::Buffer` objects. On success the byte counter is updated and `SpiStatus::SPI_OK` is returned; on failure an `SPI_WriteError` event is emitted and an error status is returned.
3. The deprecated `SpiReadWrite` handler performs the same operation but discards the status.

### 3.6. Stub Implementation

A stub implementation (`LinuxSpiDriverComponentImplStub.cpp`) is provided for platforms without Linux spidev support. The build selects the real or stub implementation based on the target platform.

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `SPI_Bytes` | FwSizeType | Cumulative bytes sent/received | LINUX-SPI-COMP-007 |

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `SPI_OpenError` | warning high | Error opening the spidev device | LINUX-SPI-COMP-006 |
| `SPI_ConfigError` | warning high | Error configuring mode, bits-per-word, or clock frequency | LINUX-SPI-COMP-006 |
| `SPI_WriteError` | warning high | Error performing a bus transfer (throttled after 5 occurrences) | LINUX-SPI-COMP-006 |
| `SPI_ConfigMismatch` | warning low | Read-back of a configured parameter did not match the written value | LINUX-SPI-COMP-006 |
| `SPI_PortOpened` | activity high | Device successfully opened and configured (declared in the model but not currently emitted) | - |

## 5. Example Uses

The typical usage pattern is:

1. **Instantiate** the component in the topology.
2. **Open the device** by calling `open(device, select, clock, spiMode)` from topology setup code before any transactions are performed. `open` returns `false` on failure. The mode defaults to `SPI_MODE_CPOL_LOW_CPHA_LOW` (mode 0).
3. **Perform transactions** by invoking the `SpiWriteRead` port with equal-sized write and read buffers.

```cpp
// Topology configuration example
spiDriver.open(0, 0, Drv::SPI_FREQUENCY_1MHZ, Drv::SPI_MODE_CPOL_LOW_CPHA_LOW);
```

Note that the caller owns the buffers passed to each port; the driver does not retain or deallocate them.

### Sequence Diagram

The following diagram shows one `SpiWriteRead` transaction on a device opened with `open`.

```mermaid
sequenceDiagram
    participant client as Client component
    participant spi as LinuxSpiDriver
    participant dev as Linux spidev
    client->>spi: SpiWriteRead(writeBuffer, readBuffer)
    alt device not open
        spi-->>client: SPI_OPEN_ERR
    else device open
        spi->>dev: ioctl(SPI_IOC_MESSAGE(1))
        dev-->>spi: status
        alt status < 1
            spi->>spi: event SPI_WriteError [Log]
            spi-->>client: SPI_OTHER_ERR
        else transfer done
            spi->>spi: telemetry SPI_Bytes [Tlm]
            spi-->>client: SPI_OK
        end
    end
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

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Drv/LinuxSpiDriver/checks/index.html)
