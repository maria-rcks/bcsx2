# The climb of the software renderer

Every change has to leave all recordings and 40 tapes of random commands bit for bit the same as `bcsx2 play --simple`, which draws one pixel at a time. Measured are user cycles (`perf stat -e cycles:u`) on a 4-core AMD EPYC VM, old and new in turn. The first change was still measured in time, which drifts by 60% there. The same program differs from itself by up to 9% in the lowest of 3 rounds, and by 2 to 7% in the mean of the fastest quarter of 16 to 20 short runs, because every process gets other memory pages. A win has to be larger than that. One tape is 61 fields.

No opponent has been measured yet.

On an Apple M2 the first renderer, before the climb, drew the teapot tape in 217 ms, the cube in 219 and the textured cube in 239, every field the same as on Linux.

## Kept

| Change | Before and after |
|---|---|
| Collect a primitive's pixels and run each step over all of them, with 8 at a time in vectors | teapot 415 to 223 ms, textured cube 501 to 143, gsKit `basic` 693 to 178, `fb` 1298 to 401. 1,000 small plain sprites per field got slower: 281 to 412 |
| Draw in blocks of 4 by 2 pixels, which are eight words in a row, for 32 and 24 bits. Use batches for primitives that end at the buffer's edge | million cycles: teapot 1323 to 1024, cube 1113 to 381, textured cube 1190 to 375, `basic` 1128 to 367, small plain sprites 2709 to 311. `font` +2%, `textures` +6% |
| The same blocks for 16-bit pictures and depth, whose words hold two blocks each, so the row path is gone. Mipmaps with a single level count as none | `clut` 3771 to 764, `textures` 1479 to 544, `font` 393 to 172, `fb` 1283 to 803, others 1 to 10% less |
| More cores draw, each its own strips of 16 rows (`src/gs/team.blood`) | Time for a tape in ms with 0, 1, 2 and 3 workers, best of 6 on 4 shared virtual cores: teapot 109, 85, 53, 58. Cube 33, 35, 22, 19. `clut` 135, 177, 122, 96. `fb` 108, 131, 98, 78. `textures` 64, 78, 86, 61. Small plain sprites 46, 59, 40, 25. The first worker only replaces the thread that prepares |
| Upload a row at a time, with the format chosen once per row | cycles without workers: `clut` -14%, `fb` -12% |
| Uploads over memory in use go onto the ring with their data, and the workers write them together. They meet on the ring, instead of the main thread waiting, when a new picture becomes a texture | SuperTux uploads its whole picture as a texture (`bench/game.sh`): 1 wait of the main thread in 90 seconds instead of 2,119 |
| Rectangles that take nothing but writing are written block by block | with the row above, the drawing of that game's 90 seconds takes 3.0 s instead of 11.2 with 3 workers |
| Convert the finished picture line by line, with a way of its own for a single visible circuit | 3.65 to 0.6 ms per picture |
| Where the scissor ends lower than the picture, claim only the rows that lie apart from the texture and the depths (`settle_fast`) | Freedoom lets the scissor end one row too late and keeps its texture right behind the picture. The main thread waited and drew alone for every picture. A tape of 61 fields: 17 waits to 1, and 215 to 68 ms on one shared virtual core |
| Claim only the pages that a texture or an upload really reaches (`pages_of`), without one more on the right | doomgl keeps a texture in the last two pages of memory, which counted as going around the end. Each of its triangles waited and was drawn alone. 21 fields: 11 waits to 1, and 69 to 19 ms with 3 workers on shared virtual cores. On the card the tape is a single pass |
| A rectangle of one color has a single answer to the test of its alpha, so decide it once (`Draw.passes`). libdraw and ps2gl clear the screen with a test that every pixel passes | one shared virtual core: cube 55 to 35 ms, textured cube 59 to 41, teapot 185 to 155 |
| On the card: join strips of one color into one rectangle, since gsKit clears the screen in strips, and clear the tiles when a pass begins with a rectangle over all of it | pixels shaded, in millions: SuperTux 169.7 to 32.1, `font` 17.5 to 0, Freedoom 22.9 to 18.4. With the row above, cube 23.5 to 0.07 and teapot 16.3 to 6.5. Time on an M2 not measured yet |
| A palette doesn't wait for what is on the ring only because it shares a page with it. Its blocks are put together from the memory and the data of the uploads on their way (`block_after`), and only one in a page that is drawn on waits | Tapes with palettes inside and beside larger uploads: 6,998 waits to 3,394 |

On an Apple M2, 3 workers are the best number: a fourth gets a slow core, and everybody waits for it.

On the graphics card, measured on an M2 in ms per tape, best of 5, next to 3 workers in the same run:

| Tape | First version | Edges, lines, points, uploads and palettes on the card too | 3 workers |
|---|---|---|---|
| teapot | 18.8 | 27.2 | 38.3 |
| textured cube | 11.2 | 11.3 | 19.7 |
| cube | 79.9 | 20.1 | 17.0 |
| gsKit basic | 64.0 | 16.8 | 25.0 |
| `clut` | 71.5 | 42.7 | 79.6 |
| `fb` | 81.9 | 38.0 | 43.7 |
| `font` | 11.6 | 10.4 | 1.6 |
| small plain sprites | 131.0 | 18.4 | 26.0 |
| SuperTux, 2 s of a level | | 101.9 | 67.3 |

The teapot got slower. That version gives the card its work in many more command buffers, 36 for the tape, which may be why.

Then the dungeon of ps2gl was the row that counted. The next three versions, in the same units:

| Tape | Before | Fewer passes | A pipeline for each state, narrow edges | 3 workers |
|---|---|---|---|---|
| dungeon | 472.9 | 704.9 | 101.5 | 311.3 |
| tricked_out | 24.4 | 29.3 | 11.3 | 38.1 |
| ps2gl's logo | 14.8 | 15.5 | 7.9 | 26.8 |
| teapot | 22.9 | 19.8 | 18.4 | 43.2 |
| textured cube | 16.9 | 11.6 | 5.1 | 19.6 |
| cube | 18.2 | 13.0 | 12.9 | 17.6 |
| gsKit basic | 17.9 | 21.5 | 7.0 | 24.0 |
| `clut` | 35.8 | 50.8 | 17.1 | 48.8 |
| `fb` | 31.0 | 34.0 | 13.5 | 40.7 |
| `font` | 3.9 | 3.8 | 5.8 | 1.0 |
| small plain sprites | 16.9 | 18.3 | 12.3 | 35.2 |
| SuperTux, 2 s of a level | 48.8 | 62.0 | 24.9 | 78.1 |

What each change is worth, measured by leaving it out:

- **A pipeline for each state** is nearly all of it. With one shader for everything, which asks for each pixel what to do, the dungeon takes 385 ms instead of 101, SuperTux 49 instead of 25.
- **Narrow edges:** a soft edge is one pixel wide, but its strip was six, and most pixels were computed and thrown away. In the dungeon that was 28 of 94 million. With strips of 1.4 pixels it takes 101 ms instead of 128. Other tapes have no soft edges.
- **Fewer passes** (textures read from their upload's data, 667 passes to 49 in the dungeon) made everything with textures slower as long as the shader had to ask for each pixel where the texture is. With the answer built in, they stay.
- Reading a texture before or after the test of the depth makes no difference.

A pipeline takes 17 to 22 ms to build the first time. So a thread of its own does that, and the general shader draws until it is ready (`src/gs/pipelines.blood`).

With that thread, and with the narrower claims above, again on the M2 (3 workers / card): cube 17.0 / 6.1, dungeon 301.5 / 96.8, Freedoom 14.2 / 8.1, basic 23.5 / 6.8, `clut` 47.3 / 16.6, `fb` 39.7 / 9.7, `font` 0.8 / 5.4, logo 25.0 / 7.4, small plain sprites 22.1 / 6.8, SuperTux 58.7 / 23.8, teapot 35.4 / 19.5, textured cube 16.7 / 3.8, tricked_out 33.1 / 6.6. 55 seconds of Freedoom take 1,925 ms instead of 3,354 with the cores, and no picture is late with either. A second run builds no pipeline and has all of them from the folder within 2 ms.

`tests/graphics/random_tape.py` makes the random tapes. With `--races` they draw much into one place and then at once use it as a texture, upload over it, copy it or see it with another width. With 0 to 3 workers they come out like `--simple`. Without either of the two waits that the first version had, all of them came out wrong. The other tapes had not noticed that.

## Tried and undone

| Change | What happened |
|---|---|
| Test the depth first, drop blocks without visible pixels, and work out color, texture place and fog in a loop each, only for the rest | 2 to 6% fewer instructions in most tapes, but no difference in cycles beyond the noise: small sprites -5.6%, then -0.1%. Copying every block even when none was dropped cost 10 to 25% in flat pictures. Worth another try with scenes that hide much more |
| Write orders for the workers field by field, only what the primitive needs, instead of copying the whole struct | no difference that the noise lets through: teapot +7%, small sprites -2% in time, and the preparing thread's own cycles between 71 and 114 million in both versions |

# The climb of the vector units

Measured is VU1 under full load: the vertex loop of ps2sdk's `vu1` sample with its own data, started again as soon as it ends, with XGKICK taken out so that nothing is drawn. The best of 5 rounds of 0.4 s on an 8-core VM. The same program differs from itself by less than 1%. The console does 294.9 million cycles per second. Every change has to leave the random programs of `docs/vu-recompiler.md` and all console tests as they are.

No opponent has been measured yet. On an Apple M2 the first machine code did 160 million (54%) and its interpreter 38. With all changes up to 456 below it did 387 million (131%), while the Mac had other work (load 4 to 5) and its interpreter did 34. Both were exact in 64,000 random programs. The M2 is what counts in the end, at 150%. It is past that now, see below.

| Change | Million cycles per second | Of the console |
|---|---|---|
| Interpreter | 34 | 11% |
| First machine code, registers in memory | 204 | 69% |
| Divide on the host and go back from the last digit, instead of working out 25 digits forward | 320 | 108% |
| Hold vector registers across a block, keep an instruction's result as its flags until something reads them, find limits and underflows with one comparison, cut for the adder by adding and taking away a power of two | 388 | 132% |
| Work out lost carries two rows at a time, with the digits cut out of the second factor by masks. Cut for the adder with a mask on x86-64. Don't rebuild the pipelines' tables at the start and end of a program | 456 | 154% |
| A short way to the lost carry when the first factor has no low bits, like 0 and 1.0, and CLIP with a table of weights | 588, and 491 for the state before measured in turns with it | 199% |

On arm64 a sum takes 12 vector instructions instead of 22, and the numbers it needs stay in registers. On an M2 that brought only 2 to 3%.

**The load test was wrong about jumps.** It ran the same data again and again, and a processor learns by heart which way each jump goes then: about 1 wrong guess per run of 36 vertices on x86-64, and 41 with values that never repeat. Even 512 sets of data in turn were learned. So `load` measures both now, and only the values that never repeat count.

On an Apple M2, screen locked, the middle of three turns:

| Change | Values that never repeat | The same again and again | `logo`, vector units | `performance`, vector units |
|---|---|---|---|---|
| Before | 444 | 480 | 1.95 ms | 0.90 ms |
| Look at eight digits of a quotient at once instead of going back one by one with a jump that nobody can foresee | 477 | 431 | 1.80 | 0.78 |
| Give that its numbers in registers instead of through memory, keep Q in one, run its last steps side by side, and send the 1 in 30 unsure ones straight to the digits | 551 (187% of the console) | 419 | 1.78 | 0.77 |
| Work out the lost carry in place when the first factor is 0 or a power of two. In `logo` 28% and in `performance` 45% of all products called the routine, 96 to 98% of them for that | 537 (182%) | 408 | 1.75 | 0.73 |

The last one loses 2% in the load test and stays, because real programs decide. The dungeon takes the same time in all of them. Left out in the last state, each alone: the divider would give 730, the carry 695, checks, exact sums and flags together 990, and all of it 3,100. What is left would pay only in tests like this one, so the climb ends here.

## Real programs

The loop that never rests hides what real programs need, so they decide the order now. Milliseconds that the vector units take per picture, the middle of three medians, old and new in turns on the 8-core VM with nothing beside them and all drawing on one core. Runs of the same program differ by up to a fifth. Doom was run once.

| Program | Before | After | What it was |
|---|---|---|---|
| ps2gl `logo` | 5.47 | 2.16 | squares, roots and reciprocals for its light, and underflows from squaring again and again, all in the interpreter |
| Doom (ps2oom), first level | 0.26 | 0.16 | every packet left machine code for three instructions, because the end follows XGKICK. And data unpacked word by word through a queue |
| ps2gl `box` | 0.17 | 0.13 | the same |
| ps2gl `performance` | 1.12 | 1.19 | the same changes, but no difference that the noise lets through |
| ps2gl `tricked_out` | 0.27 | 0.30 | no difference either |

COP2 instructions in the main processor's blocks leave their flags for whoever looks, as the units' own programs do. Old and new in turns, all drawing on one core: the dungeon game runs 174.5 instead of 184.0 billion host instructions in 20 s, and `teapot` 50.2 instead of 50.7 in 6 s. In time that is little: the main processor takes 3.32 instead of 3.39 ms per picture in the dungeon, less than the noise, and 5.33 instead of 5.59 in `teapot`.

Holding VU0's registers in ours across a block's COP2 instructions, in the places for 128-bit registers, brings the dungeon's main processor from 2.71 to 2.54 ms per picture, the middle of 9 in turns, and the whole run from 49.0 to 45.8 billion cycles. The accumulator alone saved most of the cycles, but the time per picture only moved with all of them. `teapot` shows no difference beyond the noise.

The samples themselves hardly load the units. For 2 s of console time they took with the first machine code, on the same VM: `vu1` 0.16 s and `teapot` 0.91 s, after 5.0 and 6.1 s in the interpreters. With the changes above and the main processor's divisions in machine code they take 0.09 and 0.75 s.

# The climb of the main processor

What was tried to make its translated code faster, and what it brought. Measured on a cloud machine with 4 cores of an AMD EPYC 9555P, middle of 9 runs, whole program with its start. Two runs of the same program differ by about 3%.

| Tried | Row | Before | After | Kept |
|---|---|---|---|---|
| Starting point (`bench/ee-float.elf`) | floats | | 85.8 million cycles | |
| Cut the operands of a sum without a branch, both alike, instead of finding the smaller one first | floats | 85.8 | 78.5 | yes |
| Test a result for "too large" and "too small" with one comparison | floats | 78.5, 279.8 million instructions | 78.6, 262.1 million instructions | yes: no faster, but less code |
| Divide with the console's rounding instead of to the nearest | floats, which divides three times in 40 operations | 97.7 on that day | 144.8 | yes: it is slower and right. About 100 cycles more per division. Saving fewer registers around the routine is the first thing to try |
| Go back over the exact quotient's digits with one jump per digit that nobody can foresee instead of four, take the unsure range as narrow as it really is, half as wide, and save three registers fewer | floats | 146.0, 352.8 million instructions | 123.1, 332.7 million instructions | yes: the same in 30 million random divisions |
| When a digit is unsure, look whether the ones before it lead to the same answer, before working out all 25 | floats | 123.1 | 126.4, with the older version at 148.4 in the same run | no: nothing beyond the noise |
| Write VU0's status flags in translated code instead of leaving the block for it | the dungeon game's main processor, ms per picture | 2.42 | 2.29 | yes: it does so for every triangle |
| Give the main processor's division a routine of its own, with its numbers in registers, the host's quotient cut off to a float, and one added when the digits say so | floats | 112.0 | 101.2 | yes: the same as the interpreter in 16 million divisions |
| | the dungeon game | 3.39, on a slower day of the machine | 3.12 | |
| Take the first of the division's steps back without a jump, so that the processor guesses wrong less often | floats | 114.0, 566 thousand wrong guesses | 109.5, 355 thousand | yes: the same in 16 million divisions on x86-64 and 1.6 million on arm64 |
| The same with two or three steps | floats | 114.0 | 110.4 and 112.1, 253 and 196 thousand | no: fewer wrong guesses, but more work in every division |

On an Apple M2 the two steps before these, the status flags and the division in registers, together took the dungeon game's main processor from 2.71 (3.10) to 2.36 (2.56) ms per picture, median (99%), measured in the order new, old, new. With the graphics card the whole picture went from 3.09 (3.49) to 2.71 (2.92) ms, and none was late. `bench/ee-float.elf` went from 29 to 26 ms.

With the step without a jump, `bench/ee-float.elf` takes 23 ms on the M2, after 26 before it. Other changes came in between, and the two weren't run in turns.

What the time goes into now: in the dungeon game the largest part is the vector unit's instructions in the main processor's code. About 36 of roughly 85 host instructions for each only make flags that the next one overwrites.