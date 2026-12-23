# The vector units in machine code

A plan. Only the interpreter exists, and it stays as the reference.

## What was measured

Fields computed by multiply and add instructions, in 5 seconds of ps2sdk's samples (counted in the interpreter):

| Program | Unit | Operations | At the limit, over or under | Products with a lost carry | Sums that the host cuts differently |
|---|---|---|---|---|---|
| `vu1` | VU1 | 20.1 million | 0 | 6.9% | 16.1% |
| `vu1` | VU0 | 13.6 million | 0 | 4.1% | 0.5% |
| `teapot` | VU0 | 75.9 million | 0 | 0.14% | 14.1% |
| `cube` | VU0 | 0.35 million | 0 | 1.8% | 6.2% |

Real programs multiply by round numbers a lot, so the carry is lost far more often than in random products (0.14%). Commercial games weren't measured, and they are known to reach the limits.

## What follows

- **Limits:** no clamping. Clear the host's flags at the start of a block and look at overflow and underflow at its end. If one is set, take the registers from the start of the block and interpret it. Infinity and NaN raise no flag when they come in, so a register that was loaded or converted is checked once before its first use as a float.
- **Sums:** the smaller number has to be cut to one bit below the last one of the larger. For exponents at least 2 apart, adding and taking away half of the larger one's power of two, with the sign of the smaller, does it in the host's own float unit, for four fields at once. Closer ones need nothing.
- **Products:** the carry can only be lost when bits 16 to 22 of the product are zero and the second factor doesn't end in 16 zeros. That was 7 of 100 products in the worst program, and almost all of those did lose it. So it can't be a rare way out: the rows have to be added in vector registers, for four fields at once. A constant second factor such as 1.0 or VF00w needs no test.
- **Flags:** a program is known when it is uploaded. MAC, status and clip flags are only computed where an instruction can read them 4 cycles later, or at the end. Every wait and the arrival of Q and P get fixed places.
- **Where it stops:** at XGKICK, at the end, and at a branch whose target isn't known. Blocks are kept by the content of the code memory, so uploading the same program again costs one comparison.

## Shared with the main processor

`src/jit/asm.blood` (assembler for both hosts), `cache.blood` (code memory and faults) and `carry.blood`. Still needed: arithmetic on four floats, field masks, and register keeping for vectors. Each block is compared with the interpreter on the same state, as `--compare` does for the main processor.
