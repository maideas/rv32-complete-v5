# Notes: Zc compressed extensions vs. instruction-fetch wait states

Follow-up to the hardware-implementation Q&A in [notes.md](notes.md)
("most important extensions for a wait-stated instruction memory", "second
execution path for compressed instructions"). This session's question:

> Are there compressed opcode extensions that make sense because two of
> them might be fetched together while only having the wait states once?

## The general mechanism

Any two 16-bit instructions landing in one 32-bit-aligned fetch ride the
instruction-memory wait states **once** — provided the fetch buffer pairs
them (fetch 32 bits, consume 16/32 bits, as discussed in [notes.md](notes.md)
Q1). The value of a compressed extension is therefore:

**How much it raises the density of 16-bit slots in the hottest code**
(prologues/epilogues, call sites, byte accesses, loops), because that is
what determines how often a fetch actually carries two useful instructions
instead of one instruction plus padding.

## Candidates, ranked for a flash-wait-state bottleneck

### 1. Zcmp — compressed push/pop — the biggest win

`CM.PUSH / CM.POP / CM.POPRET(Z)` encode a **full register save/restore
of up to 13 registers in a single 16-bit instruction**. A typical
leaf-function prologue that was 4–8 words (16–32 bytes of instruction
fetch ≈ 4–8 wait-stated flash reads) collapses to 2 bytes that can even
pair with the *next* instruction in the same fetch.

The key trade in this kind of system: push/pop traffic moves to the
**data bus** — which should be wait-state-free anyway (see [notes.md](notes.md)
Q1, "things that matter more than any extension"). Zcmp converts
wait-stated instruction fetches into cheap data-bus cycles. That is the
ideal exchange for a flash-bottleneck machine.

Hardware cost: a multi-cycle sequencer (stores/loads one register per
cycle), plus the spec's fault contract — a mid-sequence fault re-executes
the whole instruction; `sp`/`a0`/`ret` commit only on fault-free
completion. Modeled and tested in
[`riscv_zcmp.hpp`](../riscv_zcmp.hpp).

### 2. Zcb — density filler for common ALU/memory ops

16-bit replacements for byte/halfword loads/stores
(`c.lbu/c.lhu/c.lh/c.sb/c.sh`), unary ops (`c.not`, `c.zext.b`,
`c.sext.b/h`, `c.zext.h`) and `c.mul`. Each is a 1:1 swap of a 32-bit
instruction, so each saves one "half-fetch" — and since these appear
*inside* hot loops, they raise pair probability loop-wide. Very cheap:
mostly existing ALU/LSU datapath plus decode. Note the prerequisite
gating: `c.mul` requires M, the sext/zext forms require Zbb — so Zcb
composes with the earlier C + M + Zbb recommendation. Modeled in
[`riscv_zcb.hpp`](../riscv_zcb.hpp).

### 3. Zcmt — compressed table jumps — best call-site cost

`CM.JT / CM.JALT` replace a 32-bit `JAL`/`JALR` with 16 bits, via a
32/256-entry table in the `jvt` CSR (see the CSR reference in
[riscv_csr_reference.md](riscv_csr_reference.md)). Architecturally the
table lookup is an **implicit instruction fetch** (execute permission
required; `bus.fetch32` in the model) — placing the jump table in
zero-wait SRAM avoids the wait-stated flash bus altogether. Good for
switch dispatch and common library stubs. Hardware cost: the `jvt` CSR
(WARL: 64-byte-aligned base) plus one table-fetch stage in the jump
path, whose implicit-fetch fault contract is modeled in
[`riscv_zcmt.hpp`](../riscv_zcmt.hpp).

### 4. Zcmop — currently a non-starter

The newest one (compressed "may-be-ops") only defines NOP-reserved
encodings so far — no performance value today, only relevant for
reserving decode space for future hints.

### Zcf — already covered

Compressed FP loads/stores; relevant only together with F, and already
implemented in [`riscv_rv32fc.hpp`](../riscv_rv32fc.hpp) alongside the
base C decoder in [`riscv_rv32c.hpp`](../riscv_rv32c.hpp).

## Bottom line

For the "two 16-bit ops, wait states paid once" effect specifically:

- **Zcmp** is the standout — it doesn't just pair, it *eliminates* whole
  fetch sequences outright,
- **Zcb** maximizes pair-density inside loops,
- **Zcmt** halves jump encodings while offloading the target lookup to
  the data bus.

Together with C this is exactly the **Zce** profile that embedded
toolchains target (`-march=rv32im_zcb_zcmp_zcmt` or `_zce`), so compiler
support is good. All three are already modeled in this repository
(README ISA table in [README.md](../README.md); modules
[`riscv_zcb.hpp`](../riscv_zcb.hpp), [`riscv_zcmp.hpp`](../riscv_zcmp.hpp),
[`riscv_zcmt.hpp`](../riscv_zcmt.hpp)), including the interesting spec
corners — the push/pop fault contract and the Zcmt implicit table-fetch
fault semantics — so the reference model can serve as the golden model
when taking these to RTL. (The earlier rv32-complete-v3 tree predates
them; they were added in this line of development.)

Caveat carried over from [notes.md](notes.md): the pairing only
materializes if the fetch buffer exists and the linker aligns hot code so
instruction pairs don't straddle fetch boundaries — the extensions raise
the *odds* of a good pair, the microarchitecture has to cash them in.
