# How the parts plug in

`Machine` in `src/machine.blood` is the whole console. Every part is a set of functions on it and has one field for its own state. The EE runs until the next event, the event happens, and so on. Only the drawing goes on beside it, on other cores: `m.gs` waits for them by itself wherever that matters. Whoever reads or writes `m.mem.vram` directly calls `m.gs.catch_up()` first.

## What every part uses

| Need | Use |
|---|---|
| The time | `m.cpu.cycles`, in EE cycles (294.912 MHz). The bus runs at half of it, the IOP at an eighth |
| Something to happen later | `m.plan(.Gs, cycles)`. One time per kind of event, and `gs_due`, `vu_due` or `sif_due` is called then. For more than one, keep your own list and plan the first |
| An interrupt of the EE | `m.raise(cause)`: 0 GS, 1 SBUS, 4 VIF0, 5 VIF1, 6 VU0, 7 VU1, 8 IPU |
| Memory | `m.mem.ram`, `.pad`, `.iop`, `.vu` and `.vram` are addresses in the host. Read and write them with `peek32`, `poke32` and so on. **Mask every offset first:** nothing else keeps a program out of the host's memory |
| A console address | `m.mem.at(address)`, which also knows the places that a program made for itself with the address translation (`src/maps.blood`), or `m.mem.device_at(address)` for a device's usual one. Programs without such places pay nothing |
| The length of a line or a field | `m.video` (`src/video.blood`), never a number of your own: it depends on the mode that the program chose. In cycles of the main processor; an eighth of that on the second one |
| Something that isn't there yet | `m.miss("gs.psm 1b")`. Names of libraries, modules and devices and numbers only. **Never the program's data, its text or the names of its files:** players see this on a page (`src/wants.blood`, "What's Missing" in the menu, `--page FILE`, `--log`) and may pass it on. Kernel functions are `ee.kernel.HEX` and `iop.LIBRARY.NUMBER`, which the page turns into names |
| A program that stops by a mistake | set `m.fault` to the reason in plain words, beside `m.stopped = true` |
| A register that changes with time alone, such as a counter | Set `m.unsteady = true` when it is read. Loops that only wait are skipped to the next event, unless they read such a register. Everything else that a program can wait for has to change in an event |
| Something that calculates with floats on the main thread | Between `jit_mode` and `jit_mode_ends` (all of `Machine.run`) the thread rounds toward zero and takes tiny numbers for zero, as translated code needs it. So nothing there may use `f32` or `f64`. The graphics chip does, and without a thread of its own for it, each visit switches the mode instead |
| Work that is done ahead, or on another thread | How far it is may never decide whether or when an event is planned, since that changes the console's time. VU1's next packet is only planned once it is due before the main processor's next stop (`vu1_known`). `--counts-to` has to be the same in every run and with `--one-thread` |
| Something that a read or a kernel call changes, such as a queue that gets shorter | Set `m.quiet = false`. A loop with calls in it is skipped too, once a whole round of it left everything as it was (`waits_far` in `src/jit/idle.blood`), and this says that it didn't |
| Following a program | `if m.trace { m.note("...") }`, printed with `--trace` |

Arithmetic that a program controls goes into functions marked `@overflow(wrap)`. Without it Blood stops the emulator on an overflow.

## DMA and devices

`dma_move` in `src/dma.blood` hands a device `n` times 16 bytes at host address `at`. The device returns how many it took. After fewer than `n` the channel waits, until the device calls `m.dma_go(GIF, cycles)` (or `VIF0`, `VIF1`). A full FIFO, a stall and a masked path all work this way. Never take data and drop it.

## The parts

| Part | Its files | Functions it takes over, names and arguments unchanged | State | Tests to pass |
|---|---|---|---|---|
| Graphics | `src/gs/` | all of `src/gs/port.blood`: `gif_feed` (paths 1 to 3), `gs_download`, `gif_read`, `gif_write`, `gs_read`, `gs_write`, `GsPort.field` | `m.gs` | `gs/`, `dma/vif/mskpath3` with the vector part, ps2sdk's `draw` and `graph` samples |
| Vector units | `src/vu/` | all of `src/vu/port.blood`: `vif_feed`, `vif_tag`, `vif_read`, `vif_write`, `cop2`. XGKICK calls `gif_feed(1, ...)` | `m.vu` | `vu/`, `cpu/vu0_macro`, `dma/vif` |
| Video decoder | `src/ipu/` | `ipu_read`, `ipu_write`, `ipu_out`, `ipu_feed`, `ipu_drain`, `ipu_due`. See [video.md](video.md) | `m.ipu` | films compared with ffmpeg, by hand |
| Second processor | `src/iop/`, `src/disc/` | all of `src/iop/sif.blood` | `m.sif` | `cpu/iop`, `kernel/iop` (`.irx` files), ps2sdk's `rpc` samples |

- **VU memory** at `m.mem.vu`: VU0 code at 0, VU0 data at 0x4000, VU1 code at 0x8000, VU1 data at 0xc000, as on the EE's bus. The small ones repeat every 4 KiB.
- **Floats** are in `src/ee/float.blood`, for the EE's float unit and the vector units. [floats.md](floats.md) says what the console does and what isn't certain. All three divide with `f_quotient` and take roots with `f_root`. In machine code both are one shared routine, `vu_quotient_routine` in `src/vu/emit.blood`: the numbers go to `VU_DIVIDE` in VU0's state, a 1 in `VU_WANTS_ROOT` asks for the root of the second one, and the result is in `VU_Q_NEW`. Calls are noted in `vu_divided`, as before. So `f_sqrt` is gone, and DIV.S and SQRT.S in `src/jit/float.blood` differ only in what they put there.
- **The second processor** gets its time from `Event.Iop`, in short turns. `sif_set_dma` is the kernel's call, and `sif_from_ee` the same through DMA channel 6.
- **Freedoom draws faster on the cores than on the card.** Measured on an M2 with an early version of the card's renderer, 55 s with random buttons, ms per picture, median (99%): cores 0.91 (6.86), none of 1,401 over 16.7 ms, 3,354 ms in all. Card 0.94 (12.86), 5 over, 4,856 ms. The difference is in the graphics: 99 of 100 pictures take them under 5.71 ms on the cores and 11.46 on the card. SuperTux takes 5,383 and 5,686 ms. The last pictures are the same both ways.
- **Outside your files,** change only what your part needs, in a commit of its own.

## The Mac app

Opened by itself, `bcsx2.app` shows the library. With a disc inside (`Contents/Resources/start.iso`) it starts that game at once.

- `src/app/library.blood` knows the games: it asks a disc for its serial number and name, sorts, saves, and finds pictures. It works on a thread of its own and sleeps until the window sends something. `src/app/library.m` is only the window. They talk in short texts, which `no_library.c` reads from the standard input on Linux.
- **A game runs in a second process of the same program** (`--window --from-library --disc FILE`). So the console begins fresh each time, and whatever happens to it, the library is there afterwards. It ends with 70 when somebody quit instead of going back.
- Everything is in `~/Library/Application Support/bcsx2`: `library.json` with paths, names and the order, `covers/` with chosen pictures by serial number, and `card-1.ps2`, the one memory card that all games share, also the apps with a disc inside. `--support DIR` takes another folder.
- Disc images stay where they are. Taking a game out of the library deletes nothing. Nothing is fetched from the network, and nothing is sent.

## Names

All parts share the namespace `bcsx2`, so two parts can't both call a type `Block` or `Transfer`. Start the names of types and free functions with their part when the word is a common one, like `SifTransfer`. Functions on your own state (`Vu.start`) can't collide.

## Translated code

`src/jit/` translates the EE's code, and the interpreter stays the reference. This follows for every part:

- **Whoever changes what an EE instruction does,** also in `src/ee/float.blood`, changes `src/jit/` too. `tests/compare.sh` finds the difference: it runs programs both ways in step and compares every register.
- **`tests/before-push.sh` has to pass before anything goes to `main`,** on x86-64 and arm64. x86-64 alone once let wrong divisions through. It notes for which source it passed, and `tools/build-mac.sh` makes no package from another.
- **Wrong addresses:** a load from an odd address is only noticed in translated code when the program has a function for it (`strict` in `translate.blood`). Without one, the interpreter stops the program and translated code goes on.
- **A run has to be repeatable.** The comparison runs the console twice and expects the same. So nothing may depend on the host's time, on addresses of the host, or on which thread was faster.
- **The vector units' code** lives in the same memory. `Code.visit_state` enters it with any state's address in the register where `Cpu` is otherwise, `write_code` and `connect` place and join it, and `m.jit.resets` changes when all of it was dropped.
- **Vector operations** for both processors are in `src/jit/vector.blood`. Registers 0 to 5 are free for the length of one instruction.
- **New state that `Machine.new` can't set up** is set up in `main.blood` for both consoles of the comparison.

## Working on it

Needed: Blood 0.0.22, clang, lld, and ps2dev 2.0.0 for its samples. For the arm64 half also qemu-user, `gcc-aarch64-linux-gnu` and `libc6-dev-arm64-cross`.

| Command | What it does |
|---|---|
| `blood build -o BCSX2` | builds for this machine. For measuring, `blood build --lto full -o BCSX2`: without it, functions of other files and even single memory accesses aren't inlined. The window's picture takes three times as long then |
| `tests/before-push.sh` | all of the next six, for x86-64 and arm64, in about four minutes |
| `make -C tests/kernel` | builds our own programs for the kernel, with ps2dev. They print what is right and wrong by themselves, and `before-push.sh` runs them. No console has run them yet |
| `make -C tests/iop` | the same for the second processor: modules and libraries, exceptions, disc, controllers, cards and the sound chip's interrupts. Needs `genisoimage` too, for the discs that it makes. `slots` and `sound` ask our own drivers and ps2sdk's the same questions |
| `tests/iop/sound-models.sh BCSX2` | plays 330 notes with up to 46 voices and a stream, then noise, pitch modulation and three reverbs, and compares every sample with a model in Python. Seven seconds, and `before-push.sh` runs it too. The model was written from the same documents as the code, so it can't find a mistake in them |
| `tests/library.sh BCSX2` | the library without its window: made-up games, and what somebody does with them. A few seconds, and `before-push.sh` runs it with the inline tests of `src/app/library.blood` |
| `tests/mac/look.sh BCSX2.app FEW MANY OUT` | on a Mac: draws the library's window into pictures, light, dark, empty, with missing files and with 200 games, and says what it costs. Nothing comes onto the screen. `made-up-games.py` makes the games |
| `tests/mac/try.sh BCSX2.app GAME.iso MADE-UP.iso` | on a Mac: starts a game from the library and comes back, tries a disc that has no program, and quits while a game runs |
| `tests/mac/check.sh` | reads `src/app/mac.m` and `library.m` with stand-ins for Apple's headers, a second. A merge once left two lines there twice, which only a Mac noticed. A new call of Apple's goes into `tests/mac/apple.h` too |
| `tests/hardware.sh BCSX2 [PATTERN]` | runs ps2autotests and compares every line with what a real console printed. 76 of 78 programs match. The others are `cpu/ee_fpu/branchdelay` and `vu/lower/efu` |
| `tests/compare.sh BCSX2 FILE.elf...` | translated code against the interpreter. All 72 programs tried agree. It can't see a mistake that both make, such as a wrong event, so run the hardware tests too |
| `BCSX2 --compare --single FILE.elf` | names the block that is wrong |
| `tests/level.py BCSX2 [--wait N]` | plays the first level of the same game to its end. It reads from the game's memory where everything is and thinks ahead, so it doesn't depend on exact timing. With `--wait` everything in the level is somewhere else. It was tried with eight waits |
| `bench/game.sh BCSX2` | plays a free game from its disc into its first level, and shows how long each part took per picture. `--times-to FILE` writes the same numbers for any program |
| `tools/build-arm64.sh OUT` | the arm64 build for qemu, for the same two tests |
| `tests/vu/run.sh` | random programs for the vector units, in machine code and in the interpreter. About 20 s on 8 cores, for every change to them, `emit.blood` or the shared assembler. `long` is by hand. **`tests/vu/run.sh arm64` too:** x86-64 alone once let wrong divisions through |
| `tools/build-mac-vu.sh DIR vu1.elf...` | the same for a Mac, with VU1's speed under full load |
| `tools/mac-objects.sh IR OUT` | compiles for a Mac. **Every Mac build has to use it,** also a new one for the app: with Blood 0.0.19, clang's plain settings send Objective-C messages under wrong names. A program that contains `m.gs` also links `-lobjc -framework Foundation -framework Metal` |
| `tools/build-mac.sh DIR FILE.elf...` | a folder for a Mac with a script that links it and runs both |

What passes today has to go on passing. Write down in ORIGINS.md whatever you read. The source of GPL emulators stays closed.

**Where the time goes:** `bcsx2 --sample FILE --sample-from N --sample-to N` looks a thousand times in a second where the console's thread is, between these two pictures, and needs no tool of the system for it. The file has the samples by part of the translated code and by function, then the 40 places that were hit most, and how many samples were missed. A place next to a slow instruction gets too many of them: on an M2, changes of the float mode seemed to cost 1.5 ms of a picture, and leaving them out saved half a millisecond. So a part's sum says more than one address, and only a run before and after says what a change brought.
