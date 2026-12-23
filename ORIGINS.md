# Origins

Everything that was read to write bcsx2, from the first day. The source of PCSX2 and of every other emulator under the GPL stays closed, so that bcsx2 can be under the MIT license.

| Source | License | Used for |
|---|---|---|
| [ps2tek](https://psi-rockin.github.io/ps2tek/) | none stated, facts only | memory map, registers, DMA, GIF, GS, VIF, IOP devices |
| [ps2sdk](https://github.com/ps2dev/ps2sdk): headers and sample programs, release 2.0.0 of ps2dev | AFL 2.0 | names and numbers of kernel functions, test programs |
| [ps2autotests](https://github.com/unknownbrackets/ps2autotests): programs and results from a real console | ISC | tests |
| [Blood](https://github.com/anomalyco/blood) 0.0.19: guides, standard library, how its compiler maps executable memory | see its LICENSE | the language |
| [Issue 197 of parallel-ps2](https://github.com/libretro/parallel-ps2/issues/197), a page of a GPL emulator's repository. Only the results measured on a console were taken from it, and no source of the emulator was opened | the numbers are facts | 19 products and 5 quotients for the console's multiplier, see docs/floats.md |

General knowledge of the MIPS, arm64 and x86-64 instruction sets and of the Mach-O, ELF and Linux and macOS calling conventions came with the author, an AI model (Claude). It was trained on public text, which may include emulator source. Nothing was copied from one knowingly.

PCSX2 2.8.2 was downloaded as a program, to see which processor its Mac build is made for. It will be measured against. Its source was not opened.

[Play!](https://github.com/jpd002/Play-) may be read under its BSD license, with credit in THIRD-PARTY.md. One file was opened, `Source/gs/GsPixelFormats.cpp`, to check the order of blocks and columns in graphics memory. bcsx2 has them as formulas of its own.

[gsKit](https://github.com/ps2dev/gsKit) (AFL 2.0): its example programs are run as tests. They aren't part of this repository.
