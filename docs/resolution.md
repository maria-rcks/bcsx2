# A higher resolution on the graphics card

A plan, not built yet. The menu gets a choice of 1x, 2x and 3x, and 1x stays the default. 1x stays exactly what the console draws, and the reference.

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

## What keeps the size of a pixel

Some things have to be the same in all planes, or they come out wrong:

| What | Why | Rule |
|---|---|---|
| Sprites and rectangles with a texture at its own size | Text, status bars and copies of whole pictures begin in the middle of a texel. Half a pixel further is already the next one, so letters would lose a column and gain a wrong one | Coverage and texture place are those of the whole pixel. A copied picture still keeps its resolution, since each plane copies its own |
| Triangles that draw such a rectangle | the same, and a program may draw any rectangle as two triangles | the same rule when a step of one pixel is a step of exactly one texel, and Q doesn't change |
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
| Copies inside graphics memory (TRXDIR 2) | The processor does this today, only in plane (0, 0). It has to become a step on the card, or the copy is coarse |
| Reads what it writes in the same primitive | The processor draws this today. Only plane (0, 0) is right, so the others get a copy of the pages, and that part is coarse |
| Draws every second row for interlacing | Works, but the two halves are only put together as well as at 1x |

"Coarse" always means: looks like 1x. The rule for whole pixels is the guess in this plan, and the place to look first when something looks wrong. Blurs are the other place where 2x may look worse than 1x.

## What it costs

- **Memory:** 16 MB at 2x and 36 at 3x. The finished picture at 3x is 1920 by 1344 and needs 10.3 MB, more than the 9.4 that a page has now.
- **Pixels:** 4 and 9 times as many. In the dungeon, 94 of 98 ms are pixels on an M2, 2.4 ms per picture. That would be about 9 ms at 2x and 21 at 3x, more than the 16.7 of a picture. SuperTux takes 0.2 ms and tricked_out 0.11, so both have room. These numbers are only multiplied and not measured, and smaller triangles have other costs than large ones.
- **Loading and storing:** 9 times at 3x for each pass. This makes passes count again, which hardly mattered at 1x.
- **Uploads:** most textures never get drawn into. So each page has a mark that says "all planes are the same". Such a page is written once, and read only from plane (0, 0). Drawing into it takes the mark away, and a full upload brings it back. Without the marks, every upload costs 9 times as much and every texture is read from 9 places.
- **1x** must not get slower. N is a constant of the pipelines, like the state's answers.

## Order of work

1. Planes, passes at N, uploads into all planes, coarse copies for whatever the processor draws. Test: all tapes at 2x and 3x, plane (0, 0) against `--simple`.
2. The rule for whole pixels. Test: a tape of only such sprites has nine equal planes, and pictures of the 3D programs to look at.
3. The marks for equal pages. Test: the same sums and the same planes with and without them.
4. The window's picture and the menu. The choice takes effect at the next picture: going up copies plane (0, 0) into the others, going down needs nothing.
5. Copies inside memory on the card.

## What our tests can't show

The free programs here hardly ever use what they drew. Of 15 tapes, one reads a drawn page as a texture (gsKit `textures`, with a texture of a single pixel that looks like it was never set up), and none uploads over one. The random tapes with `--races` do all of it, and prove plane (0, 0). Whether the other planes look right there, nobody can say from random shapes. So `tests/graphics/` gets a program that does on purpose what games are known for: a picture drawn smaller and then stretched, a blur, a palette from a picture, a single channel, a mirror. It is compared with the same scene drawn directly at 2x.
