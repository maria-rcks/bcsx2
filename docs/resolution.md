# A higher resolution on the graphics card

The card can draw 2 or 3 times as fine in each direction. 1x stays the default, exactly what the console draws, and the reference.

In a window the menu has it as "Sharpness: Original, 2x, 3x", at any time while a game runs. `--scale 2` or `3` begins with it, in the emulator and in `bcsx2 play --card`.

When the card can't keep up, it goes one step down by itself, and the menu says so at the chosen entry. With room again it comes back up. `src/app/pace.blood` decides that and has the numbers:

- **Down** only for pictures that were late or left out because of the card: 6 within a second, 15 within ten, or 3 within a second when even the card's shortest time of the last 30 pictures is longer than a picture lasts. In the first second it takes 6 of the last 20. The first 15 pictures after each change don't count.
- **The card's own time alone is no reason.** macOS lowers the clock while there is room, until a picture only just fits. On an M2 the same scene took 7.4 to 17 ms, up and down every 20 pictures, and none was late.
- **Up** when that shortest time leaves room for the next step. Each try that fails doubles the wait before the next.
- While the card is behind, pictures are left out, up to 8 in a row, so that the console and its sound go on.

Before the card says that it is there, it draws up to 8 pictures of real size that nobody sees, in memory of its own. And its worker waits up to 30 ms for a missing pipeline. macOS mostly needs one millisecond for it, while the general shader took an M2 seven to ten times as long for a picture, 50 to 60 ms at 2x.

## The idea: more graphics memories, not larger pictures

The usual way keeps each drawn picture a second time as a large texture, and has to recognize when a program uses it again: as a texture, in another format, as a palette, in part, or after an upload over it. The graphics chip knows no pictures, only 4 MB of memory. So every such guess is wrong for some game, and those games then need settings of their own.

Instead, 2x keeps 4 whole graphics memories, and 3x keeps 9. Call them planes. Plane (i, j) is what a console would hold if it looked at each point i/N of a pixel further right and j/N further down. Each plane has the console's own layout, so everything that programs do with memory works in each plane as it does on the console: other formats, palettes made from pictures, single channels, buffers that overlap. Nothing has to be recognized.

**Plane (0, 0) is the console's own memory, bit for bit, at every resolution.** From that follow three things:

- What a program reads back is exact, so a game can't behave differently at 3x.
- The software renderer, and everything else that reads graphics memory, stays as it is.
- It can be tested. `play --sums` has to give the same sums at 2x and 3x as with `--simple`, for every tape.

Supersampling graphics memory isn't a new idea, and parallel-gs is known for it. Its source was not opened. This page follows from how our own card renderer already works.

## How a pass changes

- The tiles are N times as wide and high. Loading and storing go to `memory + plane * 4 MB + place(x / N, y / N)`, with the same `place` as today.
- Corners are multiplied by N. A pixel of the large picture with x % N = 0 and y % N = 0 then lies exactly where the console looks, which is why plane (0, 0) comes out the same.
- The shader works out colors, depth and texture places at x + i/N, y + j/N. A texture is read from the plane that is being drawn.
- The picture for the window takes its pixels from the planes in turn. No other scaling is needed.

## A texture that was drawn itself

Plane (i, j) holds the picture as seen i/N of a pixel further right. So what lies at place u of the picture lies at u - i/N in that plane. A texture from an upload is the same in all planes and must not be moved. The card's worker therefore keeps a mark for each block of memory: drawn into, or replaced by an upload since.

- With a filter, a drawn texture is read from the plane that is being drawn, at u - i/N and v - j/N.
- Without a filter, all planes together are a finer picture, and the closest of its pixels is taken, whichever plane has it. Where a step of one pixel is exactly one texel, that is the plane's own.
- Plane (0, 0) always does what the console does.

The first version didn't move anything. Copies looked right, but mirrored, stretched and turned pictures got ragged edges, worse than at 1x. `tests/graphics/reuse_tape.py` found that.

## What keeps the size of a pixel

Some things have to be the same in all planes, or they come out wrong:

| What | Why | Rule |
|---|---|---|
| Sprites and rectangles with a texture at its own size | Text, status bars and copies of whole pictures begin in the middle of a texel. Half a pixel further is already the next one, so letters would lose a column and gain a wrong one | Coverage and texture place are those of the whole pixel. A copied picture still keeps its resolution, since each plane copies its own |
| Triangles that draw such a rectangle | the same, and a program may draw any rectangle as two triangles | the same rule in each direction in which a step of one pixel is a step of one texel, and Q doesn't change. Without a filter, up to an eighth more or less counts as one too, since which texel is left out or drawn twice should then go by whole pixels as well |
| Any rectangle, scaled or not, upright and with a single Q | the parts of its last pixel would see texels beyond what the console sees, often a neighbor in the same texture | places are held between those of the first and the last whole pixel |
| Lines and points | at 3x a line would be a third as wide | those of the whole pixel |
| Dithering, scissor, skipped rows | belong to the pixel | the whole pixel's place |

Everything else gets finer: triangles, scaled sprites, smooth edges.

## What it breaks, and what then happens

| What a program does | At 2x and 3x |
|---|---|
| Reads a picture back | Exact, from plane (0, 0). Uploading it again makes that part coarse |
| Uploads over a drawn picture (films, software rendering) | All planes get the same data. Looks like 1x there, and is right |
| Makes a palette from a picture, or reads one as 8 bits to get a single channel | Works in each plane |
| Blurs by drawing a picture over itself, moved by a pixel | The blur is as wide as on the console. Finer pictures show it more clearly as several copies. Some players will want it off, which is a later choice and not part of this |
| Copies inside graphics memory (TRXDIR 2) | A step on the card, in each plane. Only when both places overlap, or a row goes on in the next, the processor does it, and the copy is coarse |
| Reads what it writes in the same primitive | The processor draws this today. Only plane (0, 0) is right, so the others get a copy of the pages, and that part is coarse |
| Draws every second row for interlacing | Works, but the two halves are only put together as well as at 1x |

"Coarse" always means: looks like 1x. The rule for whole pixels is the guess in this plan, and the place to look first when something looks wrong. Blurs are the other place where 2x may look worse than 1x.

## What it costs

- **Memory:** 16 MB at 2x and 36 at 3x. The finished picture at 3x is 1920 by 1344 and needs 10.3 MB, more than the 9.4 that a page has now.
- **Pixels:** 4 and 9 times as many. On an M2, microseconds per picture at 1x, 2x and 3x, before uploads were saved: dungeon 2335, 4940, 18978. SuperTux 127, 744, 2982. tricked_out 109, 615, 2146. Freedoom 135, 457, 1658. A picture has 16,683. So 2x is the target, and 3x is for light games.
- **Writing into all planes:** with every pass this cost more than most drawing. On an M2, gsKit `basic` took 111 microseconds per picture at 1x and 943 at 2x, nearly all of it for that. So the card keeps the last six surfaces, colors or depths, as textures of its own. A pass goes on in them, and the window gets its picture straight from them. Only the console's plane is written after each pass. The others get a surface when something reads it there, uploads over it, copies it, or draws there in another way. 1x doesn't do any of this.
- **Uploads:** most textures are never drawn into, so writing them into every plane would be work for nothing. Each block of memory has a mark: all planes hold the same, each holds its own, or only the console's is up to date. An upload goes into the console's plane alone, and textures that nobody drew are read from there. The others get a copy of a block only when something draws into it, shows it, or reads it together with drawn blocks. Only an upload over a part of a drawn block goes into all planes at once.
- **1x** must not get slower. N is a constant of the pipelines, like the state's answers.

## How it is tested

- Plane (0, 0) against `--simple`, for all tapes at 1x, 2x and 3x, and with a scale that changes every other field (`--scale turns`).
- The marks and the kept surfaces against a version without either, which writes everything into all planes at once: a checksum over all planes, taken whenever the main thread waits for the card.
- `tests/graphics/reuse_tape.py`, see below.

## What our tests can't show

The free programs here hardly ever use what they drew. Of 15 tapes, one reads a drawn page as a texture (gsKit `textures`, with a texture of a single pixel that looks like it was never set up), and none uploads over one. The random tapes with `--races` do all of it, and prove plane (0, 0). Whether the other planes look right there, nobody can say from random shapes. So `tests/graphics/reuse_tape.py` does on purpose what games are known for, and compares each with the same scene drawn directly. How far both are apart, as the mean difference of a color from 0 to 255:

| | 1x | 2x | 3x |
|---|---|---|---|
| copied by a rectangle, by two triangles, inside graphics memory; a palette from a picture; a single channel; a blur by one pixel | 0 | 0 | 0 |
| mirrored | 0.83 | 0.72 | 0.67 |
| half the size, then stretched | 5.96 | 5.91 | 5.86 |
| squeezed from 128 texels to 126 pixels | 1.32 | 0.83 | 0.49 |
| on a slanted wall | 1.78 | 1.12 | 0.76 |

`--check` fails when one of the first row isn't 0, when another gets worse with a higher scale, or when a texel from outside the scene shows.
