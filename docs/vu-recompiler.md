# The vector units in machine code

`src/vu/native.blood` translates the programs of both units, block by block. The interpreter (`unit.blood`, `upper.blood`, `lower.blood`, `elementary.blood`) stays the reference and does everything that isn't translated.

## How it works

- **Plan first** (`plan.blood`). A block is planned for its address and for what is still on its way in the pipelines when it begins, packed into two numbers (`VuShape`). From that, every wait, the arrival of Q and P, and which flags an instruction sees are fixed. So the same instructions can be several blocks, and a jump goes straight to the one that fits.
- **Arithmetic** (`emit.blood`). Sums and products of four floats, exact to the bit: the adder's cut with shifts per field, and the multiplier's lost carry in a shared routine that is only called when the low bits of the product allow one. COP2 in the main processor's blocks uses the same code.
- **Division and roots** in a shared routine with the results of `f_quotient` and `f_root`. It starts from the host's exact quotient or root and goes back from the last digit (`docs/floats.md`).
- **Registers** of the units stay in host registers across a block.
- **Flags** of an instruction are kept as its result in one of 8 slots, and turned into bits when something reads them or the block ends.
- **Way out.** Before anything of an instruction is written, a block can leave it to the interpreter: for a number at the limit, an underflow, or VU0's window into VU1. The state of the pipelines at that point is worked out again from the plan.
- **Blocks are kept by content.** The code memory has one number for all it holds, so a program that is uploaded again finds its blocks.
- **Translating is done by the main loop.** A block that is missing is noted and interpreted meanwhile.

Still interpreted: the elementary functions, random numbers, and the bits D, T and M.

## How it is checked

- `--compare` runs every block of the units a second time in the interpreter, from the state before it, and compares registers, flags, pipelines, time and data memory.
- Few programs at hand use the units, so `tests/vu/run.sh` makes random ones: 120,000 programs with 29 million blocks, 6 million single instructions, 60 million divisions and 6 million roots in 20 s. They found four mistakes that no sample had shown: the largest number less a lost carry, mixed-up clip bits, a quotient that arrives exactly behind a block, and in the interpreter a wait for VI00. `tests/vu/seeds` has the seeds that find them again.

**Not proven by any program from a console:** that a branch sees the old value of a whole-number register calculated right before it. Both the interpreter and the translator do it that way, after Play!.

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

On the x86-64 VM, VU1 under full load is past 150% of the console. `docs/climb.md` has the numbers. What counts is the Apple M2, and there only the first machine code has been measured (54%). Ideas for arm64, none of them tried:

1. Keep the constants of the arithmetic in registers instead of loading them each time.
2. Cut for the adder in the way that has the shortest chain on the M2.
3. Hold whole-number registers across a block too.
4. Save fewer registers around the routine for quotients.
