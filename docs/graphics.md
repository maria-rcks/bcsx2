# Graphics: what each rule is based on

The software renderer in `src/gs/` is the reference for every other renderer. No picture recorded on a real console was available when it was written, only two programs of ps2autotests that check registers. So this file says how sure each rule is.

- **Tested:** a program's result from a real console agrees.
- **Documented:** ps2tek says so, and the code does exactly that.
- **Seen in programs:** free programs that were made on a console only work this way.
- **Assumed:** general knowledge or the plainest reading. A console may show something else.

`tests/graphics/` has programs that draw, read their own picture back and print it. Run on a console, they settle the assumed rules. Their numbers next to the rules say which.

## Interface and registers

| Rule | Basis |
|---|---|
| SIGNAL and LABEL change only the masked bits of SIGLBLID, SIGNAL sets CSR bit 0 | tested: `gs/signal`, `gs/label` |
| Packed, list and image packets, and Q being 1 after each tag | documented |
| A masked path 3 puts up to 16 quadwords into its FIFO, and a transfer that fits ends | documented. The status bits meanwhile are assumed (6) |
| A path waits while another is inside a packet. Only images of path 3 can be cut, in intermittent mode | documented |
| A second SIGNAL waits until the first is cleared | assumed |
| Writing PRIM empties the vertex queue | assumed |
| XYZ3 and XYZF3 move the queue on and draw nothing | documented |

## Memory

| Rule | Basis |
|---|---|
| Order of blocks and columns in all 13 formats | agrees in every pixel with the tables of Play! for the 32-bit and 16-bit formats. For 8 and 4 bits, blocks and columns agree, and the order inside a column is assumed |
| A palette of 256 colors lies in 16 by 16 pixels with index bits 3 and 4 exchanged | seen in programs: gsKit `clut` |
| Palettes of 32 bits keep their upper halves 256 entries further on | assumed |
| Copies inside the memory go pixel by pixel in the order of TRXPOS | documented. What an overlapping copy reads is assumed |

## Which pixels are drawn

| Rule | Basis |
|---|---|
| Triangles and sprites cover the pixels whose upper left corner is inside, with the left and upper edge and without the right and lower | assumed (program 1) |
| Lines take the nearest pixel in each step along the longer direction and leave out the last | assumed (1) |
| Points take the nearest pixel | assumed (1) |
| AA1 adds the pixels just outside, always blended and without writing depth. They count with their coverage, or, when the primitive is blended anyway, with their own alpha times the coverage | assumed (1). The dungeon game of glampert's ps2-homebrew draws its flames like that: with the coverage in place of the alpha, black lines surround every particle |
| The alpha test looks at the pixel's own alpha, not at its coverage | assumed (1), for the same reason: the clear edges of those particles have to fail |

## Values inside a primitive

| Rule | Basis |
|---|---|
| Color, fog, depth, U and V change evenly and are cut to whole numbers | assumed (2). The chip steps with fewer bits, so single pixels may be off by one |
| Sprites have the color, depth and fog of their second vertex | documented for the vertex kick, assumed for Q |
| S and T lose the lower 8 bits of their fraction | documented |
| Texels are smoothed with 4 bits of position, all four weights at once | assumed (3) |
| The level of detail takes its logarithm from the exponent of Q and goes evenly between two powers | assumed |

## Colors

| Rule | Basis |
|---|---|
| Texture functions | documented for modulate and decal. Highlight is assumed |
| Fog: `(F * color >> 8) + ((255 - F) * fog color >> 8)` | documented as a formula. The same page says that 255 changes nothing, but by the formula 255 becomes 254 (4) |
| Blending: `((A - B) * C >> 7) + D`, rounded down | documented, the rounding of negative numbers is assumed (4) |
| A frame of 24 bits blends with an alpha of 128 | assumed (4) |
| Dithering is added before the color is held between 0 and 255, only for frames of 16 bits | assumed (4) |
| FRAME's mask works on the color as 32 bits | documented |

## Tests

| Rule | Basis |
|---|---|
| Alpha, destination alpha and depth test, and what a failed alpha test still writes | documented |
| With the depth test off (`ZTE` = 0) no depth is written | seen in programs: ps2sdk's `libgs/draw` never sets a depth buffer and would draw over its own picture (5) |
| Depth values too large for the format become the largest | assumed (5) |

## The picture

| Rule | Basis |
|---|---|
| Both circuits, their place, size and repeated pixels, and the merge with a fixed or the picture's alpha | documented as registers, the exact rounding is assumed. No program can read the result back |
| With `INT` and `FFMD` set, each line of the buffer is shown in both fields | assumed. The PNG has every line twice |

## On the graphics card

`src/gs/card.blood` gives primitives to the card, `metal.blood` talks to Metal, and `shader.blood` is the pixel code once more, with the same whole numbers. It has to give the same bits as the reference: `bcsx2 play --sums --card TAPE` against `--simple`. `--metal` lets the emulator draw that way. In a Mac's window the card draws unless `--hands` asks for the cores, and the menu's "Draw with the Graphics Card" changes between both while a game runs. The cores draw the first pictures, until the card is open, and all of them when no card can.

- The card reads and writes the graphics memory where it is. A pass loads the part of the picture that it touches into the card's tiles, draws, and stores it.
- What a later rectangle covers completely isn't drawn, and then nothing has to be loaded either.
- Uploads are a compute step between passes. The finished picture is another one: it goes into memory that the window shows, without a copy and without the main thread waiting.
- One shader can draw every state. For each state in use there is also a pipeline in which the state's answers are constants, and which is three to four times as fast. `key_of` in `card.blood` names it and `ASK` in `shader.blood` reads the name: whoever changes one has to change the other. A thread of its own builds them (`pipelines.blood`), and the general shader draws until one is ready. Both have to give the same bits.
- The names of the pipelines and what Metal made of them stay in a folder for the next run: `~/Library/Caches/bcsx2` in a window, otherwise only where `--cache` says. Anything in it can be deleted at any time. Files of another shader aren't used.
- `bcsx2 play --card --passes TAPE` shows the card's own time for each pass, and `--names` the pipelines that a tape wants.
- Only primitives that read what they write are left to the processor, which waits for the card first.

The shader is plain enough to be compiled as C++ on Linux with a small stand-in for Metal's header. That is how every change is tested before it runs on a Mac.
