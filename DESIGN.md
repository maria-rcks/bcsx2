# Design

bcsx2 runs PlayStation 2 programs on Apple silicon Macs and on x86-64 Linux. The Mac comes first. It is written in Blood, and no other emulator is inside.

## The console

| Part | Speed | What it does |
|---|---|---|
| EE | 294.9 MHz | Main processor: 64-bit MIPS with 128-bit registers, a float unit and 32 MB of memory |
| VU0, VU1 | 294.9 MHz | Two vector processors. VU1 turns models into triangles, usually on its own |
| GS | 147.5 MHz | Graphics chip with 4 MB of its own memory |
| IOP | 36.9 MHz | Second MIPS processor for disc, sound, controllers and memory cards |
| IPU, SPU2 | | Video decoder, and 48 voices of sound |

## Processors

**Interpreters come first and stay.** They follow the documentation, not speed. Each has to pass the tests recorded on a real console. Every recompiler is then compared with its interpreter, block by block, on the same state.

**The recompilers write arm64 and x86-64 directly.** Both share the decoder and the analysis, and differ only in the last step.

- **Quick, then good.** A block is translated in one pass the first time it runs. Hot ones are translated again as a whole loop or function, on another core, while the first version goes on running.
- **Registers stay in registers.** arm64 has 31 whole-number and 32 vector registers, enough to keep the console's busy ones loaded across blocks.
- **Memory is one instruction.** The console's addresses are one 4 GiB range on the host, with RAM mapped at each of its mirrors. A device address faults once, and that instruction is replaced by the slow path.
- **Exits, not calls.** Machine code never calls Blood. For a device or a rare instruction it returns a reason, and the loop in Blood handles it and goes back in. So a recompiler can't break a borrow that Blood believes in.
- **Floats.** The console has no infinity or NaN and rounds toward zero. The host's rounding mode does the second. For the first, a look at the host's exception flags once per block is enough, with numbers from memory checked when they are first used: in 110 million operations of four sample programs no number came near the limit. But flags don't make results exact. The host differs in the last bit for up to 7 of 100 products (the lost carry) and 16 of 100 sums (the adder's cut), and nothing reports that. [docs/vu-recompiler.md](docs/vu-recompiler.md) has the numbers and what follows.
- **VU programs are translated whole.** They are small and known when they are uploaded, so pipeline delays and unused flags are settled then. Results are kept by content.

## Threads

1. **Main:** EE, VU0, DMA, timers, and the IOP in short turns
2. **VU1,** whenever the program doesn't look at its state
3. **Graphics:** reads the GS packets, builds batches and gives them to the graphics card
4. **Sound,** woken by the output device
5. **Translation** of hot code, on a slow core

They hand over whole packets through fixed ring buffers. Whoever reads a result early waits for it. The outcome doesn't depend on which thread was faster, so a run can be repeated exactly.

## Graphics

**The software renderer is the reference.** It works on the 4 MB exactly as the chip does: the same memory layouts, whole-number blending and drawing order.

**The Metal renderer draws with triangles into tiles.** On Apple's chips a shader may read the pixel that it is about to replace, in drawing order. So the GS's own blending, masks and alpha tests run in the shader, with no copy and no pause in between. Graphics memory is shared with the processor, so a game that reads its picture back costs a wait and no transfer. Vulkan follows for Linux.

## Timing

One clock counts EE cycles. Everything that will happen, such as the end of a DMA transfer, a timer or a new picture line, waits in one queue, and the processors run until the next entry. Loops that only wait for an event jump ahead to it: time passes as before, but no work is done.

Controllers are read as late as the game allows, and a finished picture is shown at once, with none queued behind it.

## The BIOS

Programs call about 120 functions of the main kernel, and modules on the IOP. bcsx2 has its own, written from the public headers. A BIOS file of your own can be used instead. Whatever a program uses that isn't there yet goes into a log, by function and register name only, without any data from the game.

## In C or Objective-C

| File | Why |
|---|---|
| `src/app/mac.m`: window, sound output, keys and controllers, and for now putting the finished picture into the window | AppKit wants the first thread, and calls back into classes and blocks from its own threads |
| `src/app/none.c`: the same calls without a window, for Linux | tests the pace, the sound's flow and a clean end where there is no Mac |

What is shown, when, and at what speed is decided in Blood (`src/app/app.blood`). Executable memory, shared memory and the fault handler need no C.

## Why it can be faster than PCSX2

- **Its Mac build is x86-64** (checked in 2.8.2). On Apple silicon all of it runs through Rosetta, and the code that it generates while running is translated a second time. bcsx2 generates arm64 once.
- **arm64 has twice the registers,** so the console's stay loaded.
- **Flag and delay work moves** from every run of a VU program to its upload.
- **Nothing pauses:** Blood has no garbage collector, and hot paths allocate nothing.

On x86-64 Linux the first two reasons are gone, and PCSX2 has more than twenty years of tuning there. Winning on Linux is far less certain. No speed is claimed until it is measured, with the same picture on the same machine.

## What it won't match for a long time

- **Games that run.** PCSX2 plays almost the whole library, with fixes for single games collected over decades.
- **Exact bits in every float.** The console's multiplier is slightly off in ways that a few games notice.
- **Cycle-exact timing** of caches, the bus and the two-instruction pipeline. PCSX2 doesn't have all of it either.
- **Everything around it:** debugger, texture packs, achievements, network play, Windows.

## Proven first

`proofs/` has a small program for each thing that the design depends on.

| Question | Linux x86-64 | arm64 Linux (qemu) | Apple M2 |
|---|---|---|---|
| Machine code written, replaced and run from Blood | yes, 52 ns per replacement | yes | yes, 203 ns per replacement |
| 4 GiB of console addresses, mirrors, device faults caught in Blood | yes, 1.4 µs per fault | yes | yes, 2.8 µs per fault |
| Metal from Blood, with the GS's blending in the shader | | | yes: 200 layers, all 286,720 pixels right, 1.9 ms for 57 million blended pixels |
| 60 frames per second with work and allocation in each | yes, all of 1,200 ready in time | | yes, with a time constraint: all of 1,800 ready and none begun late, on a machine in use |

On the Mac, a plain thread woke 1.6 ms late in the middle and missed 5 of 600 frames, and one marked as user-interactive missed 2. So the main thread tells macOS how much time it needs in each frame (`THREAD_TIME_CONSTRAINT_POLICY`), as sound programs do.

That isn't enough for a heavy game at its own speed. On an M2 the dungeon game's main thread ran on slow cores for a third of its time, and 97 of 400 pictures came too late, although the work takes 2.7 ms when nothing waits. While a game runs, the app therefore holds an activity that is user-initiated and latency-critical (`NSProcessInfo`). Then the thread stays on the fast cores, at 1.9 to 2.0 GHz of 3.5, a picture takes 4.4 to 4.9 ms, and 1 of 400 is late. Other ways that were measured, twice each:

| Way | Whole picture, median (99%) | Late of 400 | Clock |
|---|---|---|---|
| time constraint alone | 5.0 (21.8) ms | 96 to 99 | 1.8 GHz, and 1.1 to 1.2 on slow cores |
| and the activity | 4.5 to 4.9 (5.3) | 1 | 1.9 to 2.0 |
| QoS user-interactive instead of the time constraint | 5.1 to 5.2 (6.1) | 1 to 2 | 1.7 to 1.8 |
| time constraint and a work interval with each deadline | 6.0 (6.2) | 1 | 1.5 to 1.6 |
| all of them, and awake for 5 ms before each picture | 2.6 (2.9) | 1 | 3.4 to 3.5 |

The last one is the fastest and wastes the most. It is worth another look for a game that needs more than about 10 ms.

**The order counts.** The console's own thread has to ask for the activity, and only then for its time constraint. When another thread asked for it a moment later, about 130 of the first 200 pictures were done partly on slow cores, as without it, and 15 to 48 of 760 came late. In the right order it was 0 to 19 on slow cores, and 1 or 2 late, in two rounds each. After about 200 pictures macOS had learned it by itself in every case.

A game waits while its window is minimised or the app is hidden. Then the thread gives both back, and asks again in the same order when it goes on. `run.sh` of the Mac's package fails when pictures come late, at the beginning or after a rest.

Slow cores alone are no fault. With this order the dungeon game had 1 of its first 200 pictures partly there, and 1 of 760 late, where it had been 33. Games with 1 to 3.5 ms of work for each picture had 53 to 163 there and none late. That is macOS saving the battery, and it should.
