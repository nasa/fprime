# ComCcsdsSdls (CCSDS Framing with SDLS) Subtopology — Software Design Document (SDD)

The **ComCcsdsSdls subtopologies** implement F´'s **CCSDS** communications stack for framing/deframing on the flight side, with **SDLS (Space Data Link Security) stages** inserted in the communication paths: a **decryption stage** in the uplink path and a mirrored **encryption stage** in the downlink path. As with `ComCcsds`, there are **two variants** in the same module:

1. A variant that **supplies a `Svc::ComStub`** implementation of `Svc.ComInterface` and expects to be wired to a **`Drv::ByteStreamDriverModel`** (TCP/UDP/UART, etc.), and
2. A variant that **expects an external implementation of [`Svc.ComInterface`](https://fprime.jpl.nasa.gov/latest/docs/reference/communication-adapter-interface/)** provided by the deployment.

Both variants are **composed from the `ComCcsds` layer topologies**: the `ComCcsds.SpacePacketFraming` packet layer and the `ComCcsds.TmTcFraming` transfer frame layer are imported and wired together through their **topology ports**, with the boxed **`SdlsDecryption` layer topology** (`CcsdsSdlsDeframer` → `SdlsSaRouter` → decryptor) inserted between them on the uplink path and the boxed **`SdlsEncryption` layer topology** on the downlink path. Only the SDLS instances are defined in this module; the packet and frame layer instances remain in `ComCcsds` and are configured through `ComCcsdsConfig`.

> [!WARNING]
> The **defaults are `Svc.Ccsds.ClearTextDecryptor` and `Svc.Ccsds.ClearTextEncryptor`, which provide NO security** — no confidentiality, no integrity, and no authentication. Projects requiring security must override the configuration module to select real decryptor and encryptor implementations.

---

## 1. Requirements

| ID                   | Description                                                                                                                                              | Validation |
| -------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------- | ---------- |
| SVC-COMCCSDSSDLS-001 | The subtopology shall provide the standard CCSDS framing/deframing communications stack by composing the `ComCcsds.SpacePacketFraming` and `ComCcsds.TmTcFraming` layer topologies, with SDLS decryption inserted in the uplink path. | Inspection |
| SVC-COMCCSDSSDLS-002 | The uplink path shall pass TC-deframed data through a `Svc.Ccsds.CcsdsSdlsDeframer`, which extracts the SA index and delegates decryption before Space Packet deframing. | Inspection |
| SVC-COMCCSDSSDLS-003 | Decryption requests shall be routed by SA index through a `Svc.Ccsds.SdlsSaRouter` to downstream decryptor instances.                                    | Inspection |
| SVC-COMCCSDSSDLS-004 | The decryptor choice shall be configurable via the subtopology configuration module, defaulting to `Svc.Ccsds.ClearTextDecryptor`.                       | Inspection |
| SVC-COMCCSDSSDLS-005 | The default SA map shall route SA 1 to the `PLAINTEXT` port (the default decryptor/encryptor); SA 0, reserved by CCSDS 355.0-B-2 for Extended Procedures, shall route to a port left unconnected. Any SA mapped to a `ClearText*` component is an unauthenticated path; deployments requiring security shall replace the default component (see 2.4). | Inspection |
| SVC-COMCCSDSSDLS-006 | The module shall provide a `FramingSubtopology` (external `Svc.ComInterface`) and a `Subtopology` (supplies `Svc::ComStub`) variant, mirroring ComCcsds. | Inspection |
| SVC-COMCCSDSSDLS-007 | The SDLS instance properties (base ID, decryptor and encryptor selection) shall be configurable via a `ComCcsdsSdlsConfig` module; the reused packet and frame layer instances remain configurable via `ComCcsdsConfig`. | Inspection |

---

## 2. Design & Core Functions

### 2.1 Composition

The module defines one new layer topology and reuses two from `ComCcsds`:

| Layer topology                | Source        | Contents                                                                                       |
| ----------------------------- | ------------- | ----------------------------------------------------------------------------------------------- |
| `ComCcsds.SpacePacketFraming` | reused        | Router, ComQueue, aggregator, space packet framer/deframer, APID manager, comms buffer manager.  |
| `SdlsDecryption`              | this module   | `sdlsDeframer`, `decryptionSaRouter`, `decryptor` — the boxed SDLS decryption layer (see 2.2).   |
| `SdlsEncryption`              | this module   | `sdlsFramer`, `encryptionSaRouter`, `encryptor` — the boxed SDLS encryption layer (see 2.3).   |
| `ComCcsds.TmTcFraming`        | reused        | TM framer (downlink), frame accumulator + TC deframer (uplink).                                  |

Instances defined in this module:

| Instance name  | Type (Svc)                      | Kind    | Purpose (core function)                                                                     |
| -------------- | ------------------------------- | ------- | -------------------------------------------------------------------------------------------- |
| `sdlsDeframer` | `Svc.Ccsds.CcsdsSdlsDeframer`   | Passive | Extracts the SA index from the SDLS frame and delegates decryption.                           |
| `decryptionSaRouter` | `Svc.Ccsds.SdlsSaRouter`  | Passive | Routes decryption requests by SA index to the mapped downstream decryptor.                    |
| `sdlsFramer`   | `Svc.Ccsds.CcsdsSdlsFramer`     | Passive | Delegates encryption and prepends the SA index to build the SDLS frame.                       |
| `encryptionSaRouter` | `Svc.Ccsds.SdlsSaRouter`  | Passive | Routes encryption requests by SA index to the mapped downstream encryptor.                    |
| `decryptor`    | `Svc.Ccsds.ClearTextDecryptor`* | Passive | Default decryptor for the default SA (**pass-through, NO security**). *Configurable — see 2.4. |
| `encryptor`    | `Svc.Ccsds.ClearTextEncryptor`* | Passive | Default encryptor for the default SA (**pass-through, NO security**). *Configurable — see 2.4. |

The layers are wired together exclusively through their **topology ports** (e.g. `ComCcsds.TmTcFraming.dataOut -> SdlsDecryption.dataIn`, `SdlsDecryption.dataOut -> ComCcsds.SpacePacketFraming.dataIn`); the `Subtopology` variant additionally instantiates `ComCcsds.comStub`.

> **Two variants:**
> **A. "With ComStub" (`Subtopology`):** includes `Svc::ComStub` and exposes **ByteStream** ports to your driver.
> **B. "With External ComInterface" (`FramingSubtopology`):** you **provide** an `Svc.ComInterface` implementation in the deployment.

### 2.2 Data Flow - Uplink

For reference, the standard (non-SDLS) CCSDS uplink flow is diagrammed in the
[ComCcsds SDD, "Data Flow - Uplink"](../../ComCcsds/docs/sdd.md#22-data-flow---uplink).
The SDLS stack inserts the `SdlsDecryption` layer between the transfer frame layer and
the packet layer. The `decryptionSaRouter` routes each frame by its SA index to the
decryptor mapped to that SA — the default `decryptor` on the `PLAINTEXT` port, or an
additional project-supplied decryptor connected in the deployment (see 2.4, 2.5):

```mermaid
flowchart LR
    subgraph TMTC["ComCcsds.TmTcFraming (transfer frame layer)"]
        frameAccumulator["frameAccumulator<br>Svc.FrameAccumulator"]
        tcDeframer["tcDeframer<br>Svc.Ccsds.TcDeframer"]
    end

    subgraph DEC["SdlsDecryption (this module)"]
        sdlsDeframer["sdlsDeframer<br>Svc.Ccsds.CcsdsSdlsDeframer"]
        decryptionSaRouter["decryptionSaRouter<br>Svc.Ccsds.SdlsSaRouter"]
        decryptor["decryptor*<br>Svc.Ccsds.ClearTextDecryptor"]
        decryptor2["additional decryptor<br>(project-supplied)"]
    end

    subgraph SPF["ComCcsds.SpacePacketFraming (packet layer)"]
        spacePacketDeframer["spacePacketDeframer<br>Svc.Ccsds.SpacePacketDeframer"]
        fprimeRouter["fprimeRouter<br>Svc.FprimeRouter"]
    end

    com["ComInterface"]
    fsw["Flight software<br>(command dispatch, file uplink, ...)"]

    com -->|raw bytes| frameAccumulator
    frameAccumulator -->|TC Transfer Frame| tcDeframer
    tcDeframer -->|SDLS frame| sdlsDeframer
    sdlsDeframer -->|decryptOut| decryptionSaRouter
    decryptionSaRouter -->|"saDataOut[SA 1]"| decryptor
    decryptor -->|"saDataIn[SA 1]"| decryptionSaRouter
    decryptionSaRouter -.->|"saDataOut[SA n]"| decryptor2
    decryptor2 -.->|"saDataIn[SA n]"| decryptionSaRouter
    decryptionSaRouter -->|decryptIn| sdlsDeframer
    sdlsDeframer -->|decrypted Space Packet| spacePacketDeframer
    spacePacketDeframer -->|F´ packet| fprimeRouter
    fprimeRouter -->|commands / files| fsw
```

### 2.3 Data Flow - Downlink

For reference, the standard (non-SDLS) CCSDS downlink flow is diagrammed in the
[ComCcsds SDD, "Data Flow - Downlink"](../../ComCcsds/docs/sdd.md#23-data-flow---downlink).
The SDLS stack inserts the mirrored `SdlsEncryption` layer between the packet layer and
the transfer frame layer, with the `encryptionSaRouter` routing by SA index to the
default `encryptor` or an additional project-supplied encryptor:

```mermaid
flowchart LR
    subgraph SPF["ComCcsds.SpacePacketFraming (packet layer)"]
        comQueue["comQueue<br>Svc.ComQueue"]
        spacePacketFramer["spacePacketFramer<br>Svc.Ccsds.SpacePacketFramer"]
        aggregator["aggregator<br>Svc.ComAggregator"]
    end

    subgraph ENC["SdlsEncryption (this module)"]
        sdlsFramer["sdlsFramer<br>Svc.Ccsds.CcsdsSdlsFramer"]
        encryptionSaRouter["encryptionSaRouter<br>Svc.Ccsds.SdlsSaRouter"]
        encryptor["encryptor*<br>Svc.Ccsds.ClearTextEncryptor"]
        encryptor2["additional encryptor<br>(project-supplied)"]
    end

    subgraph TMTC["ComCcsds.TmTcFraming (transfer frame layer)"]
        framer["framer<br>Svc.Ccsds.TmFramer"]
    end

    com["ComInterface"]
    src["Packet sources<br>(telemetry, events, file downlink)"]

    src -->|COM data| comQueue
    comQueue -->|Fw::Buffer| spacePacketFramer
    spacePacketFramer -->|Space Packet| aggregator
    aggregator -->|Space Packets| sdlsFramer
    sdlsFramer -->|encryptOut| encryptionSaRouter
    encryptionSaRouter -->|"saDataOut[SA 1]"| encryptor
    encryptor -->|"saDataIn[SA 1]"| encryptionSaRouter
    encryptionSaRouter -.->|"saDataOut[SA n]"| encryptor2
    encryptor2 -.->|"saDataIn[SA n]"| encryptionSaRouter
    encryptionSaRouter -->|encryptIn| sdlsFramer
    sdlsFramer -->|SDLS frame| framer
    framer -->|TM Transfer Frame| com
```

\* The `encryptor`/`decryptor` instances default to the ClearText implementations (NO
security) and are configurable — see 2.4. Dashed connections show an additional
crypto component mapped to a second SA; in the default configuration only SA 1 is
connected (see 2.5) and the second component is supplied and wired by the deployment.

The `sdlsDeframer` extracts the leading 16-bit SA index, records it in the frame context, and sends the remaining iv/data to the `decryptionSaRouter`, which maps the SA to the decryptor on the mapped port. Decrypted data flows back through the router and deframer to the `spacePacketDeframer`. Buffer ownership returns flow the reverse paths (`dataReturnIn` → `decryptReturnOut` → decryptor; decryptor `bufferReturnOut` → router `bufferReturnOut` → deframer `dataReturnOut`).

### 2.4 Replacing the Default Decryptor and Encryptor

The `decryptor` and `encryptor` instances are defined in the configuration module (`ComCcsdsSdlsConfig/ComCcsdsSdlsConfig.fpp`), not in the subtopology itself. Projects requiring security **replace** them by overriding the configuration module (CMake `CONFIGURATION_OVERRIDES`) so that the `decryptor` / `encryptor` instances are components implementing the `Svc.Ccsds.CcsdsSdlsDecrypt` / `CcsdsSdlsEncrypt` interfaces with real cryptography — for example the `Svc.Ccsds.AesGcmDecryptor` / `Svc.Ccsds.AesGcmEncryptor` pair, which additionally requires a key source wired to their `keyGet` ports and a matching `ComCcsdsConfig.Aggregator.aggregationSize` override for the added frame overhead (see 3). The replaced instances then occupy the `PLAINTEXT` router port and SA 1 of the default map.

> [!WARNING]
> Do **not** add a real decryptor *alongside* the default. The SA router dispatches on the SA index read from the incoming frame, so any SA that remains mapped to `Svc.Ccsds.ClearTextDecryptor` is a path on which every frame is accepted with no authentication, regardless of what other SAs are protected by. The same applies to `ClearTextEncryptor` on the downlink. If a deployment needs additional SAs, override the `SdlsSaRouter` configuration (`SdlsCfg.SaMap`, `SdlsCfg.SaRouterPortCount`), connect the added router ports in the deployment topology, and ensure no map entry points at a `ClearText*` component (remap it to `UNCONNECTED` or remove it). The `ClearText*` components raise a `NullCipherInUse` WARNING_HI event on every frame they handle; that event appearing in telemetry from a flight configuration indicates such a misconfiguration.

### 2.5 Default SA Map

The `SdlsSaRouter` default configuration is two deep: `{ SA 1 -> SaRouterPorts.PLAINTEXT, SA 0 -> SaRouterPorts.UNCONNECTED }`. Each subtopology connects only the `PLAINTEXT` port (the default decryptor/encryptor), which the default map reaches with SA 1; this matches the `SA_INDEX` parameter default in `Svc.Ccsds.CcsdsSdlsFramer`, so downlink frames are routed to the default encryptor with no deployment configuration. SA 0 is mapped rather than omitted because CCSDS 355.0-B-2 reserves it for Extended Procedures PDUs: routing it to the unconnected port yields `UNKNOWN_PORT`. The SA mapping is configurable by overriding the `SdlsSaRouter` configuration module. Unmapped SAs are rejected (`UNKNOWN_SA`), so the map is the allow-list of acceptable SAs: keep it to exactly the SAs a deployment's real cryptographic components serve.

Uplink and downlink are separate simplex security associations (CCSDS 355.0-B-2 §2.3.1.1). Each direction has its own router instance and its own table, so both may carry the same SA index without either accepting the other's traffic; the TM and TC authenticated data differ in length and layout, so cross-direction authentication cannot succeed regardless.

### 2.6 Required Inputs for Operation

* **Rate Groups:** Connect a rate group to the **`comQueueRun`** (telemetry send rate) and **`aggregatorTimeout`** topology ports.
* **Transport Endpoint:** wire the ComStub ByteStream ports (variant A) or an external `Svc.ComInterface` (variant B) as documented in the usage note in `ComCcsdsSdls.fpp`.

In the default clear-text configuration no SDLS instance requires a `configure()` call: both SA routers build their tables from the shared `SdlsCfg.SaMap` default. A deployment that selects a real crypto implementation (see 2.4) should give each router its own table via `SdlsSaRouter::configure()` (see the `SdlsSaRouterCfg.fpp` annotation), and adopts whatever setup that component requires — for the AES-GCM pair, a key source: `Svc.Ccsds.SdlsFileKeyManager` needs `configure(path, keySize)` before the first frame, and is not instantiated by this subtopology.

## 3. Configuration

`ComCcsdsSdlsConfig` supplies the `BASE_ID` for the SDLS instances and the `decryptor` and `encryptor` instance definitions (see 2.4). The reused packet and transfer frame layers are configured through `ComCcsdsConfig` (queue sizes, priorities, buffer sizing, memory allocator), exactly as when using `ComCcsds` directly. The deployment's `TopologyState` must also have a `ComCcsds::SubtopologyState` member named `comCcsds`, which carries the [runtime spacecraft ID](../../ComCcsds/docs/sdd.md#43-runtime-spacecraft-id).

`Svc.Ccsds.CcsdsSdlsFramer` prepends a 2-byte SA index to each aggregate, so projects must set `ComCcsdsConfig.Aggregator.aggregationSize = Svc.Ccsds.TmDataFieldSize - Svc.Ccsds.SdlsSaIndexSize` minus any per-frame overhead the encryptor adds, so that the encrypted aggregate plus the SA index fills the TM data field exactly. With the size-preserving clear-text default that is `TmDataFieldSize - SdlsSaIndexSize`; the AES-256-GCM pair adds 28 bytes (12-byte IV plus 16-byte MAC), so `aggregationSize = Svc.Ccsds.TmDataFieldSize - Svc.Ccsds.SdlsSaIndexSize - 28` (986 for the default 1024-byte frame). Because the TM frame is fixed-size, every encryptor reachable through the encryption SA router must produce the same output size. The aggregator idle-fills each aggregate to `aggregationSize` before it reaches the encryptor, so idle data is authenticated and encrypted along with the packets; the First Header Pointer is relative to the data following the SA index (the SDLS security header is not part of the TM data field per CCSDS 355.0-B). The subtopology checks at compile time (`static_assert` in the `sdlsFramer` instance's `configComponents` phase) that `aggregationSize + SdlsSaIndexSize` fits the TM data field. The exact fit is only enforced at runtime, and how depends on the encryptor: with a size-preserving encryptor an undersized aggregate reaches `TmFramer::dataIn_handler` and asserts on the first frame; with `AesGcmEncryptor` an aggregate larger than `TmDataFieldSize - SdlsSaIndexSize - 28` exceeds its `MAX_OUTPUT_SIZE`, so every frame fails with `EncryptionFailed` and is dropped (no assert, and the events cannot reach the ground). Projects selecting an encryptor with per-frame overhead should pin the fit next to the encryptor instance selection, e.g. `static_assert(ComCcsdsConfig::Aggregator::aggregationSize + Svc::Ccsds::SdlsSaIndexSize + 28 == Svc::Ccsds::TmDataFieldSize, "...")`.

## 4. See Also

- [ComCcsds subtopology](../../ComCcsds/docs/sdd.md)
- [`Svc::Ccsds::CcsdsSdlsDeframer`](../../../Ccsds/CcsdsSdlsDeframer/docs/sdd.md)
- [`Svc::Ccsds::CcsdsSdlsFramer`](../../../Ccsds/CcsdsSdlsFramer/docs/sdd.md)
- [`Svc::Ccsds::SdlsSaRouter`](../../../Ccsds/SdlsSaRouter/docs/sdd.md)
- [`Svc::Ccsds::ClearTextDecryptor`](../../../Ccsds/ClearTextDecryptor/docs/sdd.md)
- [`Svc::Ccsds::ClearTextEncryptor`](../../../Ccsds/ClearTextEncryptor/docs/sdd.md)
