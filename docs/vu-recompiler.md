# The vector units in machine code

`src/vu/native.blood` translates the programs of both units, block by block. The interpreter (`unit.blood`, `upper.blood`, `lower.blood`, `elementary.blood`) stays the reference and does everything that isn't translated.

## How it works

- **Plan first** (`plan.blood`). A block is planned for its address and for what is still on its way in the pipelines when it begins, packed into two numbers (`VuShape`). From that, every wait, the arrival of Q and P, and which flags an instruction sees are fixed. So the same instructions can be several blocks, and a jump goes straight to the one that fits.
- **Arithmetic** (`emit.blood`). Sums and products of four floats, exact to the bit: the adder's cut with shifts per field, or on arm64 with `frintz` after moving both numbers by a power of two, and the multiplier's lost carry in a shared routine that is only called when the low bits of the product allow one. COP2 in the main processor's blocks uses the same code.
- **Division and roots** in a shared routine with the results of `f_quotient` and `f_root`. It starts from the host's exact quotient or root and goes back from the last digit (`docs/floats.md`).
- **Registers** of the units stay in host registers across a block.
- **Flags** of an instruction are kept as its result in one of 8 slots, and turned into bits when something reads them or the block ends.
- **Way out.** Before anything of an instruction is written, a block can leave it to the interpreter: for a number at the limit, a sum that underflows, or VU0's window into VU1. A product that underflows stays: a tiny number in its slot stands for that flag. The state of the pipelines at that point is worked out again from the plan.
- **Blocks are kept by program.** A program is what its first instruction can get to, and its number is made from only that. So one that is loaded again finds its blocks, whatever others left behind it in the memory. A jump by a register that goes to an unknown place makes it a larger program from there on. The code is kept with it, so that it can still be translated when another one is in the memory already: `box` asked 12,500 times for the same 32 blocks before, and 150 times now.
- **Translating is done by the main loop.** A block that is missing is noted and interpreted meanwhile.

Still interpreted: the elementary functions with a series (sine, arc tangent, power), random numbers, and the bits D, T and M. In the programs below nearly nothing leaves: in 10 s of `logo` 2,000 instructions of 180 million cycles, and in Doom 150.

## How it is checked

- `--compare` runs every block of the units a second time in the interpreter, from the state before it, and compares registers, flags, pipelines, time and data memory.
- Real programs with a VU1 of their own: ps2gl's `box`, `logo`, `performance`, `lesson5` and `tricked_out`, 5.7 million blocks in one pass, and ps2oom with Freedoom for 68 s, into its first level, 0.75 million blocks. No difference. `--press` works in a comparison too, so games can be taken to their levels.
- `--compare` also compares VU0's registers and flags, ten times per field, and after every block with `--single`.
- `tests/vu/run.sh` has random blocks of the main processor too, full of COP2 instructions, flags, quotients and branches: 240,000 of them in a few seconds. They found that a quotient on its way was one cycle early behind a block, and that CFC2 and CTC2 didn't see one that had arrived. No console program had shown either. Every second one also starts programs on VU0 and looks at them with interlocks and without, which found four more mistakes: a program read on behind its M bit before the main processor had written, a quotient that was begun right before it got lost, translated VU0 was up to a block ahead of what the main processor saw, and a wait could end before the program did.
- `tests/vu/programs` has small programs of our own for VU0 beside the main processor (`macro`), the D and T bits (`stops`) and packets that are held up (`kicks`), and programs that are loaded over each other (`overlays`). They say themselves what is wrong. What is right in them comes from ps2tek, and no console has run them yet.
- They don't reach everything, so `tests/vu/run.sh` makes random ones: 120,000 programs with 29 million blocks, 6 million single instructions, 60 million divisions and 6 million roots in 20 s. They found five mistakes that no sample had shown: the largest number less a lost carry, mixed-up clip bits, a quotient that arrives exactly behind a block, an elementary function that changed the P just arriving, and in the interpreter a wait for VI00. `tests/vu/seeds` has the seeds that find them again.

**Not proven by any program from a console:** that a branch sees the old value of a whole-number register calculated right before it. Both the interpreter and the translator do it that way, after Play!.

**When VU1 runs.** It runs ahead until it does something that others can see: a packet or its end. That waits until its time has come (`vu1_run` in `src/vu/port.blood`), and the main loop has one event for exactly then. Before each stretch of the main processor's program, the main loop makes sure that nothing of VU1's is due earlier than the stretch ends (`vu1_known`). What a program reads of its memory is as it was when it ran, so data that come under a running program without the double buffer may be seen late. On a console that is a race as well. **This is a known difference.** The page counts how often it could matter (`m.vu.late`): an UNPACK without the double buffer's bit or without an offset, or the main processor writing into VU1's data, while a program runs. Without a line on the page it was never. After the first time the unit stays within 256 cycles of the main processor.

**On a thread of its own** (`src/vu/ahead.blood`). With `--pace vu1=on` and enough cores, another thread runs the whole program from its start to its end, and writes down each packet with its data and its time. The main thread sends them when their time has come. When a packet has to wait until the one before is drawn, all later times move by that wait. For everything else that the thread can't know, a packet held up behind another path or somebody who looks at the unit's memory, the main thread goes back to the state before the program and runs it again, up to exactly that moment. So the result is the same as with `--one-thread`, and doesn't depend on which thread is faster. `--counts-to` has a column for how often that was.

**Not like a console yet:** a packet is read as a whole when XGKICK takes effect. A console reads it while it sends it, 16 bytes in two cycles, so a program can still finish the end of a packet that is already on its way. No program at hand does that. And what a break of a unit leaves in VPU-STAT isn't in the documents that were read.

## What was measured before

The host's own results differ from the console's in the last bit, and no exception flag shows it. Counted in 5 seconds of ps2sdk's samples:

| Program | Unit | Operations | At the limit, over or under | Products with a lost carry | Sums that the host cuts differently |
|---|---|---|---|---|---|
| `vu1` | VU1 | 20.1 million | 0 | 6.9% | 16.1% |
| `vu1` | VU0 | 13.6 million | 0 | 4.1% | 0.5% |
| `teapot` | VU0 | 75.9 million | 0 | 0.14% | 14.1% |
| `cube` | VU0 | 0.35 million | 0 | 1.8% | 6.2% |

Commercial games weren't measured, and they are known to reach the limits.

## Next

Nothing for speed: no game at hand is held up by the units. Ideas that weren't tried: whole-number registers held across a block, one test instead of two for a product and its sum, and going on in machine code when a turn's time is up and nothing else waits.
