# The vector units in machine code

`src/vu/native.blood` translates the programs of both units, block by block. The interpreter (`unit.blood`, `upper.blood`, `lower.blood`, `elementary.blood`) stays the reference and does everything that isn't translated.

## How it works

- **Plan first** (`plan.blood`). A block is planned for its address and for what is still on its way in the pipelines when it begins, packed into two numbers (`VuShape`). From that, every wait, the arrival of Q and P, and which flags an instruction sees are fixed. So the same instructions can be several blocks, and a jump goes straight to the one that fits.
- **Arithmetic** (`emit.blood`). Sums and products of four floats, exact to the bit: the adder's cut with shifts per field, or on arm64 with `frintz` after moving both numbers by a power of two, and the multiplier's lost carry in a shared routine that is only called when the low bits of the product allow one. COP2 in the main processor's blocks uses the same code.
- **Division and roots** in a shared routine with the results of `f_quotient` and `f_root`. It starts from the host's exact quotient or root and goes back from the last digit (`docs/floats.md`).
- **Registers** of the units stay in host registers across a block.
- **Flags** of an instruction are kept as its result in one of 8 slots, and turned into bits when something reads them or the block ends.
- **Way out.** Before anything of an instruction is written, a block can leave it to the interpreter: for a number at the limit, a sum that underflows, or VU0's window into VU1. A product that underflows stays: a tiny number in its slot stands for that flag. The state of the pipelines at that point is worked out again from the plan.
- **Blocks are kept by content.** The code memory has one number for all it holds, so a program that is uploaded again finds its blocks.
- **Translating is done by the main loop.** A block that is missing is noted and interpreted meanwhile.

Still interpreted: the elementary functions with a series (sine, arc tangent, power), random numbers, and the bits D, T and M. In the programs below nearly nothing leaves: in 10 s of `logo` 2,000 instructions of 180 million cycles, and in Doom 150.

## How it is checked

- `--compare` runs every block of the units a second time in the interpreter, from the state before it, and compares registers, flags, pipelines, time and data memory.
- Real programs with a VU1 of their own: ps2gl's `box`, `logo`, `performance`, `lesson5` and `tricked_out`, 5.7 million blocks in one pass, and ps2oom with Freedoom for 68 s, into its first level, 0.75 million blocks. No difference. `--press` works in a comparison too, so games can be taken to their levels.
- `--compare` also compares VU0's registers and flags, ten times per field, and after every block with `--single`.
- `tests/vu/run.sh` has random blocks of the main processor too, full of COP2 instructions, flags, quotients and branches: 240,000 of them in a few seconds. They found that a quotient on its way was one cycle early behind a block, and that CFC2 and CTC2 didn't see one that had arrived. No console program had shown either. They never start a program on VU0.
- They don't reach everything, so `tests/vu/run.sh` makes random ones: 120,000 programs with 29 million blocks, 6 million single instructions, 60 million divisions and 6 million roots in 20 s. They found five mistakes that no sample had shown: the largest number less a lost carry, mixed-up clip bits, a quotient that arrives exactly behind a block, an elementary function that changed the P just arriving, and in the interpreter a wait for VI00. `tests/vu/seeds` has the seeds that find them again.

**Not proven by any program from a console:** that a branch sees the old value of a whole-number register calculated right before it. Both the interpreter and the translator do it that way, after Play!.

**Known to be too fast:** when a second packet is kicked while the first is still held up behind another path, VU1 goes on, and a console would stop it. Both are drawn in the right order. `kick_held` in `src/vu/port.blood` was meant for this, but the graphics side takes every packet at once and keeps what can't leave yet in `m.gs.kicked`. No program at hand shows it.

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

`docs/climb.md` has the numbers. What counts is the Apple M2. In the real programs above, graphics takes the most time and the units a third or less. In `logo`, the heaviest for them, the blocks themselves come first, then the interface that unpacks, then quotients.

1. Hold whole-number registers across a block too.
2. One test instead of two for a product and its sum, if the M2 gains from it.
3. Go on in machine code when a turn's time is up and nothing else waits: most visits end only because of that.
