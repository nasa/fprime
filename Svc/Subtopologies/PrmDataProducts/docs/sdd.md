# PrmDataProducts Subtopology — Software Design Document (SDD)

The **PrmDataProducts subtopology** packages [`Svc::PrmDpWriter`](../../../PrmDpWriter/docs/sdd.md) together with the data product services it needs — a **data product manager**, a **data product file writer**, and a dedicated **buffer manager** — into a single pre-wired subtopology. On command it takes a snapshot of a range of parameter values held by a parameter database and writes that snapshot to disk as one or more data products.

The subtopology is self-contained apart from the parameter database: it exposes a single `getPrmOut` port that the including deployment connects to a `Svc::PrmDb` (or any other component providing `Fw.PrmGet`).

Note that the subtopology is named `PrmDataProducts`, not `PrmDpWriter`: an FPP subtopology may not share a name with a component it instantiates, because the generated topology code refers to both by that name from inside the component's own `Svc` namespace.

## 1. Requirements

| ID                      | Description                                                                                                        | Validation |
| ----------------------- | ------------------------------------------------------------------------------------------------------------------ | ---------- |
| SVC-PRMDATAPRODUCTS-001 | The subtopology shall provide **parameter snapshot data product generation** on command.                             | Inspection |
| SVC-PRMDATAPRODUCTS-002 | The subtopology shall provide **data product container allocation and forwarding** for the snapshots it generates.   | Inspection |
| SVC-PRMDATAPRODUCTS-003 | The subtopology shall provide **writing of the generated data products to disk**.                                    | Inspection |
| SVC-PRMDATAPRODUCTS-004 | The subtopology shall provide **buffer management** for the data product containers.                                 | Inspection |
| SVC-PRMDATAPRODUCTS-005 | The subtopology shall **configure the snapshot container size to match its buffer store size**, from one constant.   | Inspection |
| SVC-PRMDATAPRODUCTS-006 | The subtopology shall support **configurable buffer store properties** (size, count, allocator ID) and **directory**. | Inspection |
| SVC-PRMDATAPRODUCTS-007 | The subtopology shall expose an **output port for querying parameter values** from a parameter database.             | Inspection |
| SVC-PRMDATAPRODUCTS-008 | The subtopology shall expose a **notification port for each data product file written**, for cataloging.             | Inspection |
| SVC-PRMDATAPRODUCTS-009 | The subtopology shall expose **rate-group connection points** for its components' telemetry.                         | Inspection |

## 2. Design & Core Functions

### 2.1 Instance Summary

| Instance name        | Type (Svc)     | Kind    | Purpose (core function)                                                     |
| -------------------- | -------------- | ------- | --------------------------------------------------------------------------- |
| `prmDpWriter`        | `PrmDpWriter`  | Active  | On `REQUEST_DP`, queries a parameter range and packs the values into containers. |
| `prmDpMgr`           | `DpManager`    | Active  | Allocates the containers and forwards the filled ones downstream.             |
| `prmDpFileWriter`    | `DpWriter`     | Active  | Writes the filled containers to disk as `.fdp` files.                         |
| `prmDpBufferManager` | `BufferManager`| Passive | Supplies the buffers the containers are built in.                             |

The file writer instance is named `prmDpFileWriter` rather than `prmDpWriter` because the snapshot generator holds that name within the subtopology.

### 2.2 Internal Wiring

* `prmDpWriter.productGetOut -> prmDpMgr.productGetIn` — synchronous container allocation per snapshot chunk.
* `prmDpWriter.productSendOut -> prmDpMgr.productSendIn` — filled containers handed back to the manager.
* `prmDpMgr.bufferGetOut -> prmDpBufferManager.bufferGetCallee` — container buffer allocation.
* `prmDpMgr.productSendOut -> prmDpFileWriter.bufferSendIn` — filled containers to the writer.
* `prmDpFileWriter.deallocBufferSendOut -> prmDpBufferManager.bufferSendIn` — buffers returned to the pool after the write.

`prmDpWriter` uses the synchronous (`Fw.DataProductSync`) data product interface only; no asynchronous request path is wired, since a snapshot allocates its next container inline as it fills the current one.

### 2.3 Configuration Hooks inside the Subtopology

* **prmDpWriter**: `configureDp()` is called at startup with `PrmDataProductsConfig::BuffMgr::dpBufferStoreSize`.
* **prmDpBufferManager**: One buffer bin is set up at startup from the same `dpBufferStoreSize` constant plus `dpBufferStoreCount`, and cleaned up at teardown. Because the container size and the bin size come from one constant, the two cannot drift apart — a mismatch would otherwise show up only as a run-time allocation failure.
* **prmDpFileWriter**: The data product directory `PrmDataProductsConfig::Paths::dpDir` is created at startup and passed to `configure()`. Directory creation is idempotent, so sharing the directory with another subtopology's writer is safe regardless of configuration order.

### 2.4 Required Inputs for Operation

The `PrmDataProducts` subtopology is not a stand-alone application. It requires connections from the including deployment topology:

* **Parameter database** (required): Connect `getPrmOut` to a parameter database's `getPrm` port, e.g. `FileHandling.prmDb.getPrm`. Until it is connected, `REQUEST_DP` is rejected with a `NotConfigured` event and an `EXECUTION_ERROR` response.
* **Rate group** (required for telemetry): Connect scheduler outputs to `prmDpBufferManagerSchedIn`, `prmDpFileWriterSchedIn` and `prmDpMgrSchedIn`.
* **Cataloging** (optional): Connect `dpWrittenOut` to a `Svc::DpCatalog` `addToCat` port for the written files to be added to that catalog as they are written. `prmDpFileWriter` guards on connection, so the port may be left unconnected. Note that this does not keep the files out of a catalog: with the default `Paths.dpDir` (`./DpCat`) they are in the `DataProducts` catalog directory, so the next `BUILD_CATALOG` catalogs them and `START_XMIT_CATALOG` downlinks them. Point `Paths.dpDir` at a directory no catalog scans to keep them on disk only.
* **Health** (optional): `prmDpWriter` supports the health-ping interface; `PingEntries.hpp` supplies its WARN/FATAL counts.

### 2.5 Timing

A `REQUEST_DP` probes the requested range in slices of at most `Svc::PrmDpWriterCfg::IDS_PER_SLICE` IDs, returning to the component's message queue between slices, so a health ping waits for at most one slice rather than for a whole request. Projects that raise `IDS_PER_SLICE` should check the `PingEntries.hpp` counts against their ping rate-group period.

## 3. Usage

### 3.1 Exposed Topology Ports

| Port | Direction | Underlying port | Purpose |
| --- | --- | --- | --- |
| `getPrmOut` | output | `prmDpWriter.getPrm` | Parameter value queries to a parameter database |
| `dpWrittenOut` | output | `prmDpFileWriter.dpWrittenOut` | Notification of each data product file written |
| `prmDpFileWriterProcOut` | output | `prmDpFileWriter.procBufferSendOut` | Processing hook for written data products (e.g. compression) |
| `prmDpBufferManagerSchedIn` | input | `prmDpBufferManager.schedIn` | Rate-group scheduling for buffer manager telemetry |
| `prmDpFileWriterSchedIn` | input | `prmDpFileWriter.schedIn` | Rate-group scheduling for file writer telemetry |
| `prmDpMgrSchedIn` | input | `prmDpMgr.schedIn` | Rate-group scheduling for data product manager telemetry |

### 3.2 Example Usage

```fpp
topology Flight {
  instance FileHandling.Subtopology
  instance PrmDataProducts.Subtopology

  connections PrmDataProducts {
    PrmDataProducts.Subtopology.getPrmOut -> FileHandling.prmDb.getPrm
  }

  connections RateGroups {
    rg1Hz.RateGroupMemberOut[3] -> PrmDataProducts.Subtopology.prmDpBufferManagerSchedIn
    rg1Hz.RateGroupMemberOut[4] -> PrmDataProducts.Subtopology.prmDpFileWriterSchedIn
    rg1Hz.RateGroupMemberOut[5] -> PrmDataProducts.Subtopology.prmDpMgrSchedIn
  }
}
```

To have the parameter snapshots cataloged and downlinked by the [`DataProducts`](../../DataProducts/docs/sdd.md) subtopology's catalog, also connect:

```fpp
  connections PrmDataProducts_DataProducts {
    PrmDataProducts.Subtopology.dpWrittenOut -> DataProducts.dpCat.addToCat
  }
```

With the default `Paths.dpDir` the files already land in that catalog's directory, so no `dpDirs` change is needed.

The `Ref` test deployment wires `getPrmOut` and the three rate-group ports, and deliberately leaves `dpWrittenOut` unconnected.

## 4. Configuration

Configure the subtopology in `Svc/Subtopologies/PrmDataProducts/PrmDataProductsConfig/PrmDataProductsConfig.fpp`:

* **Base ID** — Base identifier for the subtopology (`0x08000000`); component IDs are offset from this base.
* **QueueSizes / StackSizes / Priorities / CpuAffinities** — Per-instance task properties for the three active components. Keep the `prmDpMgr` and `prmDpFileWriter` queue sizes larger than `BuffMgr.dpBufferStoreCount`, with room for commands: every buffer can be queued at once, and their input ports assert on a full queue.
* **BuffMgr** — Buffer store size and count, and the buffer manager allocator ID. `dpBufferStoreSize` is both the buffer bin size and the container size passed to `configureDp()`: a parameter entry larger than `dpBufferStoreSize - Fw::DpContainer::MIN_PACKET_SIZE` is dropped from the snapshot with a throttled `RecordTooLarge` warning. The allocator ID must be unique among the IDs a deployment passes to a single allocator (`DataProducts` uses 300 and 301, `DpCompression` uses 301; this subtopology uses 302).
* **Paths** — The directory the data product files are written to, defaulting to the `DataProducts` catalog directory `./DpCat`.

The component-level constants — the default container priority, the maximum IDs per request, and the IDs per slice — live with the component, in `default/config/PrmDpWriterCfg.fpp`.

The memory allocator used by the subtopology is provided by `PrmDataProductsSubtopologyConfig.cpp` (`PrmDataProducts::Allocation::memAllocator`).

## 5. Traceability Matrix

| Requirement ID          | Satisfied by                                                        |
| ----------------------- | ------------------------------------------------------------------- |
| SVC-PRMDATAPRODUCTS-001 | `prmDpWriter` — `Svc.PrmDpWriter`                                   |
| SVC-PRMDATAPRODUCTS-002 | `prmDpMgr` — `Svc.DpManager`                                        |
| SVC-PRMDATAPRODUCTS-003 | `prmDpFileWriter` — `Svc.DpWriter`                                  |
| SVC-PRMDATAPRODUCTS-004 | `prmDpBufferManager` — `Svc.BufferManager`                          |
| SVC-PRMDATAPRODUCTS-005 | `PrmDataProductsConfig::BuffMgr::dpBufferStoreSize`, used by both the `configureDp()` call and the buffer bin setup |
| SVC-PRMDATAPRODUCTS-006 | `PrmDataProductsConfig::BuffMgr` and `PrmDataProductsConfig::Paths` constants |
| SVC-PRMDATAPRODUCTS-007 | `getPrmOut` topology port                                           |
| SVC-PRMDATAPRODUCTS-008 | `dpWrittenOut` topology port                                        |
| SVC-PRMDATAPRODUCTS-009 | `prmDpBufferManagerSchedIn`, `prmDpFileWriterSchedIn`, `prmDpMgrSchedIn` topology ports |
