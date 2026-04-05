# gem5 Out-of-Order CPU — Speculative Execution Trace Probe

This package is a **source-level patch** for [gem5](https://www.gem5.org/)’s **classic Out-of-Order (O3) CPU** model. It adds lightweight **instrumentation** that prints **human-readable, line-oriented events** to **stdout** as the simulated core fetches instructions, executes memory operations speculatively, resolves branches, retires squashed instructions, and updates ROB occupancy.

Typical uses:

- Building **cycle-oriented execution traces** for downstream tools (parsers, monitors, RTL replay).
- Studying **Spectre-like** behavior (mispredicted branches, transient loads/stores) in a controlled simulator.
- Correlating **PC**, **instruction sequence number**, and **simulation tick** across the O3 pipeline stages.

The patch is **orthogonal** to any particular consumer: it only emits text. You can redirect simulator output to a file and post-process it with your own pipeline.

> **Security note:** The workloads you run may include **intentionally vulnerable** microbenchmarks. Use only in trusted, isolated environments.

---

## Table of contents

- [What gets logged](#what-gets-logged)
- [Log line reference](#log-line-reference)
- [Instrumentation points (where hooks run)](#instrumentation-points-where-hooks-run)
- [Per-instruction metadata (`DynInst`)](#per-instruction-metadata-dyninst)
- [Integration into gem5](#integration-into-gem5)
- [Enabling / disabling output](#enabling--disabling-output)
- [Limitations and caveats](#limitations-and-caveats)
- [Repository layout](#repository-layout)
- [License](#license)

---

## What gets logged

All lines use a fixed tag prefix **`[SAB]`** (historical name; you may change the strings in `spectre_probe.cc` if you prefer a neutral prefix).

Events include:

| Category | Meaning |
|----------|---------|
| **FETCH** | An instruction enters the machine from the fetch stage (PC and sequence number assigned). |
| **SPEC_LOAD** | A **load** begins execution in the LSQ while still **speculative** (not yet committed). |
| **SPEC_STORE** | A **store** begins execution in the LSQ while still speculative. |
| **BR_RESOLVE** | A **control-flow** instruction has **executed**; branch outcome vs. prediction is known. |
| **SQUASH** | A **squashed** instruction reaches the **head of the ROB** and is **retired without commit** (speculation undone). |
| **ROB** | **Reorder buffer occupancy** after an instruction is inserted or after the head retires. |

---

## Log line reference

Format is stable and **grep-friendly**. Fields use lowercase `name=value` where noted.

### `[SAB][FETCH]`

```text
[SAB][FETCH]        pc=0x<addr> sn=<seq> tick=<tick>
```

| Field | Meaning |
|-------|---------|
| `pc` | Architectural instruction address at **fetch** (`instAddr()`). |
| `sn` | **Instruction sequence number** (unique dynamic instruction id in O3). |
| `tick` | gem5 **simulation time** (`curTick()`), in ticks (default gem5 resolution: 1 tick = 1 ps unless you change it). |

### `[SAB][SPEC_LOAD]`

```text
[SAB][SPEC_LOAD]    pc=0x<addr> sn=<seq> tick=<tick> cache_miss=<0|1>
```

- Emitted when **`executeLoad`** runs for an instruction that is not yet squashed or committed.
- **`cache_miss`:** The probe API supports a boolean **L1 data-cache miss** indicator. In the stock hook, the call site may omit this argument so it defaults to **0**; wire `onSpecLoad(..., cacheMiss)` from your cache/MMU path if you need accurate miss bits.

### `[SAB][SPEC_STORE]`

```text
[SAB][SPEC_STORE]   pc=0x<addr> sn=<seq> tick=<tick>
```

- Emitted when **`executeStore`** initiates access for a speculative store.

### `[SAB][BR_RESOLVE]`

```text
[SAB][BR_RESOLVE]   pc=0x<addr> sn=<seq> miss=<0|1> pred=<0|1> tick=<tick> br_indirect=<0|1>
```

| Field | Meaning |
|-------|---------|
| `miss` | **1** if the branch **mispredicted** (`mispredicted()`), else **0**. |
| `pred` | **1** if the predictor said **taken** (`readPredTaken()`), else **0**. |
| `br_indirect` | **1** if the instruction is an **indirect** control transfer (`isIndirectCtrl()`), else **0**. |

Only **control** instructions that have **finished execute** generate this line.

### `[SAB][SQUASH]`

```text
[SAB][SQUASH]       sn=<seq>
```

- Logged when a **squashed** instruction is **removed from the ROB** at commit-stage retirement (not the same tick as issue; it reflects **lifecycle cleanup** of wrong-path instructions).

### `[SAB][ROB]`

```text
[SAB][ROB] depth=<n> tick=<tick>
```

- **`depth`:** Current count of instructions in the ROB (`numInstsInROB`) after **insert** or after **head retire**.

---

## Instrumentation points (where hooks run)

| gem5 file (under `src/cpu/o3/`) | Trigger | Probe call |
|----------------------------------|---------|------------|
| **`fetch.cc`** | After an instruction object is built and enqueued from fetch | `onFetch(pc, sn, tick)`; also sets `sabFetchTick` on the `DynInst`. |
| **`lsq_unit.cc`** | Start of **`executeLoad`** (non-squashed, non-committed) | `onSpecLoad(...)`; sets `sabWasSpecLoad`. |
| **`lsq_unit.cc`** | Start of **`executeStore`** (non-squashed, non-committed) | `onSpecStore(...)`; sets `sabWasSpecStore`. |
| **`iew.cc`** | After **`isControl()`** instruction **`setExecuted()`** | `onBranchResolve(pc, sn, miss, predTaken, tick, isIndirect)`; sets `sabBranchMiss`, `sabPredTaken`. |
| **`commit.cc`** | ROB head is **squashed** and about to **retire** | `onSquash(sn)`. |
| **`rob.cc`** | After **`insertInst`** / **`retireHead`** updates occupancy | `onROBDepth(depth, tick)`. |

---

## Per-instruction metadata (`DynInst`)

File **`dyn_inst.hh`** adds optional **bitfields / ticks** on `BaseO3DynInst` (or your local `DynInst` typedef) for cross-stage correlation:

```cpp
Tick  sabFetchTick     = 0;
bool  sabPredTaken     = false;
bool  sabActualTaken   = false;   // reserved / future use in some trees
bool  sabBranchMiss    = false;
bool  sabWasSpecLoad   = false;
bool  sabWasSpecStore  = false;
```

These are set at the same places as the probe calls where applicable. Downstream code or debuggers can use them without parsing stdout.

---

## Integration into gem5

1. **Copy or merge** the patched sources into your gem5 tree’s **`src/cpu/o3/`** directory so that they replace (or three-way-merge with) upstream `fetch.cc`, `iew.cc`, `lsq_unit.cc`, `rob.cc`, `commit.cc`, `dyn_inst.hh`, `lsq_unit.hh` as shipped in this repository.
2. **Add** **`spectre_probe.cc`** and **`spectre_probe.hh`** next to those files.
3. **Register the compilation unit** in **`SConscript`**: ensure a line such as  
   `Source('spectre_probe.cc')`  
   appears alongside the other O3 `.cc` files (this repo’s `SConscript` already includes it).
4. **Rebuild** your ISA target, e.g.:  
   `scons build/RISCV/gem5.opt -j$(nproc)`  
   (adjust for X86, ARM, etc., if you port the patch).

**Version compatibility:** The patch matches a **specific gem5 O3 snapshot**. Forward-porting may require resolving conflicts when upstream changes `fetch`, `IEW`, `LSQ`, `ROB`, or `commit`. Treat this as a **maintenance fork** of those files.

---

## Enabling / disabling output

In **`spectre_probe.cc`**, logging is gated by:

```cpp
#define SAB_DEBUG 1
```

Set **`SAB_DEBUG`** to **`0`** to compile out **`printf`**-style tracing (keeps hooks callable for future use, but silences stdout).

For large runs, **redirect stdout** to a file or pipe to a filter; printf can dominate I/O time.

---

## Limitations and caveats

- **Volume:** FETCH logs **every** fetched instruction; traces grow quickly.
- **`cache_miss` on SPEC_LOAD** may be **always zero** unless you extend the LSQ hook with real miss information from the cache model.
- **SQUASH** fires on **ROB retire of squashed head**, not necessarily on the same cycle as the mispredict or flush in every microarchitectural detail—validate timing against your use case.
- To convert **`tick`** to CPU cycles, use your system’s clock period in ticks (e.g. `system.clk_domain.clock` in gem5 configs).
- **Tag prefix `[SAB]`** is cosmetic; rename in `spectre_probe.cc` if you publish a standalone trace format.

---

## Repository layout

| Path | Role |
|------|------|
| `spectre_probe.hh` / `spectre_probe.cc` | Singleton **`SpectreProbe`**; static methods **`onFetch`**, **`onSpecLoad`**, **`onSpecStore`**, **`onBranchResolve`**, **`onSquash`**, **`onROBDepth`**. |
| `SConscript` | Registers **`spectre_probe.cc`** with the O3 build (plus standard O3 sources). |
| `dyn_inst.hh` | Extra **`sab*`** fields on dynamic instructions. |
| `fetch.cc`, `iew.cc`, `lsq_unit.cc`, `lsq_unit.hh`, `rob.cc`, `commit.cc` | Upstream O3 sources with **minimal** added includes and hook calls. |

---

## License

The **`SConscript`** (and the bulk of gem5’s O3 sources) carries the **BSD-style** copyright notices from the gem5 project (e.g. Regents of the University of Michigan and contributors). **Your** redistribution must **preserve** those notices in `SConscript` and in any upstream gem5 files you distribute. The **Spectre probe** additions (`spectre_probe.*` and the small hook diffs) should be marked with your copyright and license choice **compatible** with gem5’s terms if you merge into gem5 mainline or ship a combined tree.

For pure documentation purposes: treat this README as **CC-BY-4.0** or your preferred doc license unless you state otherwise in the repository root.

---

## Citation

If you use this instrumentation in research, cite **gem5** and your own artifact; optionally cite the **Spectre** family of papers if your work analyzes speculative execution attacks.
