# Machine-Mode-Only RV32: Which CSRs Exist?

This document answers the question: *which CSR registers does a
machine-mode-only RV32 implementation (no S-mode, no U-mode) have?*

It is a distilled view of the RISC-V Privileged Architecture v1.12
viewed through this model's implementation in `riscv_zicsr.hpp`
(integrated by `riscv_cpu.hpp`). For per-CSR read/write behavior,
WARL legalization, trap entry/exit effects, and field layouts, see
the full [CSR reference](riscv_csr_reference.md).

## Mandatory machine CSRs

Every M-mode hart must have the following trap-setup and
trap-handling registers. These always exist in this model regardless
of `CPUConfig`.

### Machine trap setup

| Address | Name    | Access | Purpose |
|---------|---------|--------|---------|
| 0x300   | `mstatus`   | MRW | Global status; in an M-only hart only the MIE/MPIE/MPP (and FS/SD, with F) fields matter |
| 0x301   | `misa`      | MRW | Implemented ISA extensions (WARL; read gives the implemented extensions, writes may be partially ignored) |
| 0x304   | `mie`       | MRW | Interrupt-enable bits |
| 0x305   | `mtvec`     | MRW | Trap vector base and mode (direct or vectored) |
| 0x310   | `mstatush`  | MRW | RV32-only upper half of `mstatus`; implemented as WARL all-zero (little-endian hart; writes ignored) |

### Machine trap handling

| Address | Name    | Access | Purpose |
|---------|---------|--------|---------|
| 0x340   | `mscratch` | MRW | Software scratch register (typically saved/restored in trap handlers) |
| 0x341   | `mepc`     | MRW | Trap return PC |
| 0x342   | `mcause`   | MRW | Trap cause (exception code or interrupt bit + code) |
| 0x343   | `mtval`    | MRW | Trap value (bad address, faulting instruction bits, or 0) |
| 0x344   | `mip`      | MRW | Interrupt-pending bits; in an M-only hart MSIP/MTIP/MEIP are all read-only in `mip` (driven via platform interrupt lines) |

### Machine information registers (read-only)

These may be hardwired to zero, but they must *exist* as readable
CSRs. Writes raise an illegal-instruction exception (address bits
[11:10] = `11` mark them read-only).

| Address | Name | Access | Purpose |
|---------|------|--------|---------|
| 0xF11   | `mvendorid`  | MRO | Vendor ID (JEDEC manufacturer code or 0) |
| 0xF12   | `marchid`    | MRO | Architecture ID (0 is legal) |
| 0xF13   | `mimpid`     | MRO | Implementation ID/revision (0 is legal) |
| 0xF14   | `mhartid`    | MRO | Hart ID; must be readable in M-mode even in a single-hart system |

## Conditional / optional CSRs

Whether these exist depends on configuration and privilege-spec
version:

- **Counters.** `mcycle`/`mcycleh` (0xB00/0xB80) and
  `minstret`/`minstreth` (0xB02/0xB82), plus the user-mode read-only
  shadows `cycle`/`cycleh`, `instret`/`instreth` (0xC00/0xC80,
  0xC02/0xC82) and `time`/`timeh` (0xC01/0xC81, only if a timer
  exists). Technically optional in the bare privileged spec, but
  required by many profiles (e.g. RVA22/RVA20 require `cycle` and
  `instret`). The model implements the machine counters plus the
  user shadows; access from U-mode is additionally gated by
  `mcounteren`.
- **`medeleg`/`mideleg` (0x302/0x303).** Required only if S-mode
  exists. In an M-only hart they are either absent or (legally)
  hardwired to zero. The model implements them behind the S-mode
  option (`enable_s_mode`); without S-mode they do not exist.
- **`mcounteren` (0x306).** Only meaningful if U-mode exists (it
  gates user access to the counter shadows). The model implements it
  unconditionally so the address is always legal in M-mode.
- **`menvcfg`/`menvcfgh` (0x30A/0x31A) and `mconfigptr` (0xF15).**
  Required from privilege spec 1.12 onward (RVA22 mandates them); on
  older implementations they don't exist. The model implements
  `menvcfg`/`menvcfgh` as WARL all-zero (no envcfg features) and
  `mconfigptr` as read-only zero.
- **`fflags`/`frm`/`fcsr` (0x001–0x003).** Present only if the F
  extension is implemented. In an M-only hart with F they are
  readable/writable in M-mode despite their URW address encoding.
  The model conditions them on the F extension (`f_extension`).
- **`jvt` (0x017).** Only with Zcmt. The model creates it when the
  Zcmt extension is enabled.

## CSRs that must NOT exist

Everything in the S-mode range (0x100–0x1FF: `sstatus`, `stvec`,
`satp`, `sepc`, ...) and the hypervisor range (0x200–0x2FF). An
M-only hart raises an *illegal-instruction* exception on access to
any of these addresses. In the model this falls out of the general
existence rule: only the CSRs of the configured implementation are
present, and the privilege bits [9:8] of the address (decoded by
`CSRPermissions::from_address`) enforce the minimum privilege.

## Summary

The minimal guaranteed set for an M-only RV32 hart is:

- Trap setup/handling: `mstatus` (+ `mstatush` on RV32 when needed),
  `misa`, `mie`, `mtvec`, `mscratch`, `mepc`, `mcause`, `mtval`,
  `mip` — 9–10 CSRs.
- Read-only ID registers: `mvendorid`, `marchid`, `mimpid`,
  `mhartid` — 4 CSRs.

That gives roughly **13–14 mandatory CSRs**, with the counters,
`menvcfg`/`mconfigptr` (priv 1.12+), the delegation registers, and
the extension-conditional FP/JVT CSRs added on top depending on the
configuration.
