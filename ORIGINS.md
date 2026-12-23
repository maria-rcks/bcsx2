# Origins

Everything that was read to write bcsx2, from the first day. The source of PCSX2 and of every other emulator under the GPL stays closed, so that bcsx2 can be under the MIT license.

| Source | License | Used for |
|---|---|---|
| [ps2tek](https://psi-rockin.github.io/ps2tek/) | none stated, facts only | memory map, registers, DMA, GIF, GS, VIF, IOP devices |
| [ps2sdk](https://github.com/ps2dev/ps2sdk): headers and sample programs, release 2.0.0 of ps2dev | AFL 2.0 | names and numbers of kernel functions, test programs |
| [ps2sdk](https://github.com/ps2dev/ps2sdk) at eea1c68, for the second processor: the headers of its modules, their export tables, the main processor's side of files, modules, discs, controllers and memory cards | AFL 2.0 | numbers and arguments of kernel functions, structures and messages of remote calls |
| ps2sdk at eea1c68: `iop/system/threadman/src`, `iop/system/sifcmd/src` | AFL 2.0 | how the thread manager and remote calls behave, read once. `sifcmd` says that it is based on a module of Sony's SDK 3.1.0, so nothing was taken from it but the order of the messages. About 35 other files there say the same and were not opened |
| [psx-spx](https://psx-spx.consoledev.net/soundprocessingunitspu/), the page about the sound chip | none stated, facts only | voices, envelopes, noise, reverb and their tables |
| ps2sdk at eea1c68: `iop/sound/libsd/src`, `iop/sound/audsrv/src`, `iop/memorycard/mcman/src/mcsio2.c`, `iop/memorycard/mcserv/src`, `iop/input/padman/src/padData.c` | AFL 2.0 | what drivers write to the sound chip, the serial port and memory cards, and what they expect back. Two tables of pitches are numbers that follow from the scale itself, and were compared |
| [ps2autotests](https://github.com/unknownbrackets/ps2autotests): programs and results from a real console | ISC | tests |
| [Blood](https://github.com/anomalyco/blood) 0.0.19: guides, standard library, how its compiler maps executable memory | see its LICENSE | the language |
| [Issue 197 of parallel-ps2](https://github.com/libretro/parallel-ps2/issues/197), a page of a GPL emulator's repository. Only the results measured on a console were taken from it, by a script that kept nothing but rows of numbers. One of those rows was a comment that also named a source file of the emulator (its path, no code). Neither that file nor any other source of it was opened. docs/floats.md says what comes out without these numbers | the numbers are facts | 19 products and 5 quotients for the console's multiplier, see docs/floats.md |
| Samples of [ps2gl](https://github.com/ps2dev/ps2gl): `box`, `logo`, `performance`, `lesson5`, `tricked_out` | see its repository | VU1 programs to test and measure with. They are run, and nothing of them is in this repository. Only the instructions that left machine code were looked at, one by one |
| [SuperTux for the PS2](https://github.com/headshot2017/supertux-ps2) v0.1.1a and [ps2oom](https://github.com/Arawn-Davies/ps2oom) with [Freedoom](https://github.com/freedoom/freedoom) 0.13.0 | GPL-2.0, GPL-2.0 and BSD | free games to test with. They are run, and nothing of them is in this repository. For the first, the main processor's instructions around one waiting loop were read |

General knowledge of the MIPS, arm64 and x86-64 instruction sets and of the Mach-O, ELF and Linux and macOS calling conventions came with the author, an AI model (Claude). It was trained on public text, which may include emulator source. Nothing was copied from one knowingly.

PCSX2 2.8.2 was downloaded as a program, to see which processor its Mac build is made for. It will be measured against. Its source was not opened.

[Play!](https://github.com/jpd002/Play-) may be read under its BSD license, with credit in THIRD-PARTY.md. One file was opened, `Source/gs/GsPixelFormats.cpp`, to check the order of blocks and columns in graphics memory. bcsx2 has them as formulas of its own.

[gsKit](https://github.com/ps2dev/gsKit) (AFL 2.0): its example programs are run as tests. They aren't part of this repository.

The formats of CSO and CHD images, of LZMA and FLAC data, and of the file system on memory cards were written from the same general knowledge, and checked against files made by `chdman` 0.264 and cards written by ps2sdk's driver.
