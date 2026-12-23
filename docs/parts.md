# How the parts plug in

`Machine` in `src/machine.blood` is the whole console. Every part is a set of functions on it and has one field for its own state. Nothing runs beside it yet: the EE runs until the next event, the event happens, and so on.

## What every part uses

| Need | Use |
|---|---|
| The time | `m.cpu.cycles`, in EE cycles (294.912 MHz). The bus runs at half of it, the IOP at an eighth |
| Something to happen later | `m.plan(.Gs, cycles)`. One time per kind of event, and `gs_due`, `vu_due` or `sif_due` is called then. For more than one, keep your own list and plan the first |
| An interrupt of the EE | `m.raise(cause)`: 0 GS, 1 SBUS, 4 VIF0, 5 VIF1, 6 VU0, 7 VU1, 8 IPU |
| Memory | `m.mem.ram`, `.pad`, `.iop`, `.vu` and `.vram` are addresses in the host. Read and write them with `peek32`, `poke32` and so on. **Mask every offset first:** nothing else keeps a program out of the host's memory |
| Something that isn't there yet | `m.miss("gs.psm 1b")`. Names and register numbers only, never the program's data |
| A register that changes with time alone, such as a counter | Set `m.unsteady = true` when it is read. Loops that only wait are skipped to the next event, unless they read such a register. Everything else that a program can wait for has to change in an event |
| Following a program | `if m.trace { m.note("...") }`, printed with `--trace` |

Arithmetic that a program controls goes into functions marked `@overflow(wrap)`. Without it Blood stops the emulator on an overflow.

## DMA and devices

`dma_move` in `src/dma.blood` hands a device `n` times 16 bytes at host address `at`. The device returns how many it took. After fewer than `n` the channel waits, until the device calls `m.dma_go(GIF, cycles)` (or `VIF0`, `VIF1`). A full FIFO, a stall and a masked path all work this way. Never take data and drop it.

## The parts

| Part | Its files | Functions it takes over, names and arguments unchanged | State | Tests to pass |
|---|---|---|---|---|
| Graphics | `src/gs/` | all of `src/gs/port.blood`: `gif_feed` (paths 1 to 3), `gs_download`, `gif_read`, `gif_write`, `gs_read`, `gs_write`, `GsPort.field` | `m.gs` | `gs/`, `dma/vif/mskpath3` with the vector part, ps2sdk's `draw` and `graph` samples |
| Vector units | `src/vu/` | all of `src/vu/port.blood`: `vif_feed`, `vif_tag`, `vif_read`, `vif_write`, `cop2`. XGKICK calls `gif_feed(1, ...)` | `m.vu` | `vu/`, `cpu/vu0_macro`, `dma/vif` |
| Second processor | `src/iop/` | all of `src/iop/sif.blood`, which today only answers the calls needed to start and print | `m.sif` | `cpu/iop`, `kernel/iop` (`.irx` files), ps2sdk's `rpc` samples |

- **VU memory** at `m.mem.vu`: VU0 code at 0, VU0 data at 0x4000, VU1 code at 0x8000, VU1 data at 0xc000, as on the EE's bus. The small ones repeat every 4 KiB.
- **Floats** are in `src/ee/float.blood`, for the EE's float unit and the vector units. They are exact against the console except for the last bit of some products: the console's multiplier loses it, for example in 1.0 × 0x3fffffff. `f_mul` is the place, and the vector tests should show the rule.
- **The second processor** gets its time from `Event.Iop`, in short turns. `sif_set_dma` is the kernel's call, and `sif_from_ee` the same through DMA channel 6.
- **Outside your files,** change only what your part needs, in a commit of its own.

## Working on it

`blood build`, then `tests/hardware.sh BCSX2 [PATTERN]` runs ps2autotests side by side and compares every line with what a real console printed. All that pass today have to go on passing. Write down in ORIGINS.md whatever you read. The source of GPL emulators stays closed.
