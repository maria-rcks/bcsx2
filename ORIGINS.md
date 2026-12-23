# Origins

Everything that was read to write bcsx2, from the first day. The source of PCSX2 and of every other emulator under the GPL stays closed, so that bcsx2 can be under the MIT license.

| Source | License | Used for |
|---|---|---|
| [ps2tek](https://psi-rockin.github.io/ps2tek/) | none stated, facts only | memory map, registers, DMA, GIF, GS, VIF, IOP devices |
| [ps2sdk](https://github.com/ps2dev/ps2sdk): headers and sample programs, release 2.0.0 of ps2dev | AFL 2.0 | names and numbers of kernel functions, test programs |
| [ps2sdk](https://github.com/ps2dev/ps2sdk) at eea1c68, for the second processor: the headers of its modules, their export tables, the main processor's side of files, modules, discs, controllers and memory cards | AFL 2.0 | numbers and arguments of kernel functions, structures and messages of remote calls |
| ps2sdk at eea1c68: `iop/system/threadman/src`, `iop/system/sifcmd/src` | AFL 2.0 | how the thread manager and remote calls behave, read once. `sifcmd` says that it is based on a module of Sony's SDK 3.1.0, so nothing was taken from it but the order of the messages. About 35 other files there say the same and were not opened |
| [ps2autotests](https://github.com/unknownbrackets/ps2autotests): programs and results from a real console | ISC | tests |
| [Blood](https://github.com/anomalyco/blood) 0.0.19: guides, standard library, how its compiler maps executable memory | see its LICENSE | the language |

General knowledge of the MIPS, arm64 and x86-64 instruction sets and of the Mach-O, ELF and Linux and macOS calling conventions came with the author, an AI model (Claude). It was trained on public text, which may include emulator source. Nothing was copied from one knowingly.

PCSX2 2.8.2 was downloaded as a program, to see which processor its Mac build is made for. It will be measured against. Its source was not opened.

[Play!](https://github.com/jpd002/Play-) may be read under its BSD license, with credit in THIRD-PARTY.md. It has not been opened so far.
