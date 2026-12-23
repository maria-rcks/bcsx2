# The video decoder (IPU)

`src/ipu/` decodes MPEG-1 and MPEG-2 video in hardware's place: `ipu.blood` has the registers, commands and DMA, `block.blood` the bits and one block of 8 by 8 samples, `color.blood` the colours, and `tables.blood` the standard's code tables.

A command works one macroblock per event. When it runs out of bits, or 128 bytes wait to be taken away, it stays where it is until DMA goes on. The input holds 10 quadwords. Only a block that needs more than that gets more.

## What was compared

| What | With | Result |
|---|---|---|
| Intra pictures through `IDEC` and through `BDEC`: both scans, both coefficient tables, field transforms, uneven steps, 10-bit precision | ffmpeg, each value of red, green and blue | 96 to 97 of 100 the same, the rest off by 1 to 4, no macroblock wrong |
| MPEG-2 with predicted pictures, through ps2sdk's `libmpeg` | a decoder in Python, written from the standard, with the library's own rounding of colour vectors | no value off by more than 5 |
| MPEG-1, B pictures and interlaced films, through `libmpeg` | ffmpeg | they run through. The library's mistakes below hide how exact they are |

The films were made by ffmpeg, 176 by 144, and nothing here was compared with a real console.

Two mistakes in ps2sdk's `libmpeg` show up on any console, so don't look for them here:
- `_MPEG_put_chroma_XY` and `_MPEG_avg_chroma_XY` take the first line of a block from the wrong column, unless its x is 2 or 3. `mtsab $zero, 1` comes two instructions too early.
- Colour vectors are halved by shifting. The standard rounds towards zero, which differs for negative odd ones.

## What is assumed

| What | Why |
|---|---|
| 1000 EE cycles for a macroblock | no source |
| Brightness goes from 16 to 235 in `CSC` and `IDEC`, with weights in 1/128 | that is how the standard's films are made. Play! takes 0 to 255 |
| How the cosine transform and the colours round | no source |
| `PACK`, `SETVQ`, `SETTH`, dithering, 16-bit output, and the sign bit of `IDEC` | written from the documentation and never tried |
