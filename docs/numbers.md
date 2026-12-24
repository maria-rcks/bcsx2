# Numbers

Microseconds for one picture, without the start. The programs are examples of gsKit and of the free PS2 SDK. They are small and mostly wait for the next picture, so this says little about games.

## On a Mac

MacBook Air with M2, 2026-12-23, in use, with a load of about 3. Every emulator draws with the graphics card and runs as fast as it can, one after the other.

| program | bcsx2 | Play! | PCSX2 | bcsx2, double resolution | Play!, double | PCSX2, double |
|---|---|---|---|---|---|---|
| gskit-alpha | **110** | 289 | 5,011 | 660 | 286 | 4,631 |
| gskit-basic | **111** | 279 | 4,609 | 846 | 320 | 4,797 |
| gskit-bigtex | **97** | 590 | 4,685 | **560** | 776 | 4,774 |
| gskit-clut | 279 | 257 | 5,025 | 1,099 | 398 | 4,769 |
| gskit-clutcsm | **163** | 247 | 4,962 | 815 | 388 | 7,201 |
| gskit-fb | **219** | 933 | 3,834 | **833** | 920 | 4,677 |
| gskit-font | **48** | 262 | 4,941 | **168** | 266 | 6,574 |
| sdk-draw-cube | **13** | 224 | 4,609 | **13** | 253 | 5,956 |
| sdk-draw-texture | **15** | 221 | 4,609 | **17** | 256 | 4,609 |
| sdk-draw-vu1 | **621** | 837 | 4,890 | **624** | 862 | 9,413 |

Bold is where bcsx2 is ahead of both: 9 of 10 at normal resolution, 6 of 10 at double. All three draw all ten.

**PCSX2 needs about the same time for all ten**, 3.8 to 5.0 ms, whatever they draw. These programs ask the console again and again whether the next picture may begin. PCSX2 seems to work through all of that: its main thread is busy all the time. bcsx2 recognises it and skips it. A game that keeps the console busy leaves less to skip, so don't expect these distances there.

Two free games were tried too, SuperTux and Freedoom. In PCSX2 with the free BIOS below they stop before they begin, so there is no fair time for them. In bcsx2 both start.

## On Linux, beside emulators written in Rust

A virtual machine with 8 cores of an AMD EPYC and no graphics card, 2026-12-24. All draw with the processor.

| program | bcsx2 | Ether | ps2emu |
|---|---|---|---|
| gskit-alpha | **539** | 2,046 | 88,207 |
| gskit-basic | **589** | 3,609 | 89,631 |
| gskit-bigtex | 545 | 530 | 91,484 |
| gskit-clut | **1,274** | 4,471 | 91,904 |
| gskit-clutcsm | **1,085** | 3,943 | 87,737 |
| gskit-fb | 1,290 | 995 | 85,629 |
| gskit-font | **129** | 2,254 | 90,931 |
| sdk-draw-cube | **196** | 2,197 | 76,096 |
| sdk-draw-texture | **233** | 2,019 | 90,165 |
| sdk-draw-vu1 | **1,081** | 2,177 | 81,149 |

[ps2emu](https://github.com/emuforge/ps2emu) draws all ten rightly. [Ether](https://github.com/br3ldDEV/Ether) draws three of them rightly, gskit-alpha, gskit-clut and sdk-draw-cube, and the rest wrong or not at all.

Not in the table: [PS2e](https://github.com/yuias/PS2e) needs the BIOS of a console and shows a black picture with the free one. [pups2](https://github.com/ollef/pups2) and [RustEE](https://github.com/cakehonolulu/RustEE) weren't measured: the first only runs in a window, the second only with a BIOS. [ps2rs](https://github.com/ihor-tarasov/ps2rs) has a few instructions so far.

## Memory and size

| | bcsx2 | Play! | PCSX2 |
|---|---|---|---|
| memory for sdk-draw-vu1, MB | 53 | 233 | |
| the Mac app, MB | 2.5 | | 115 |

## How it was measured

- **Versions:** bcsx2 ab86e41, Play! fcca0c4a in a build of its own, PCSX2 2.8.2, ps2emu 5a67934, Ether e780ef3.
- **PCSX2** exists for the Mac only for Intel processors and runs through Rosetta. It was started with [OpenPS2BIOS](https://github.com/TamaribaEmu/OpenPS2BIOS) 0.8, a free BIOS, and with no speed limit. With the BIOS of a console it may behave differently.
- **Programs:** built with ps2dev 2.0.0, with their pictures and fonts inside and a counter that rises with each field. PCSX2 is timed by that counter, twice for two seconds, and the better counts. bcsx2: the fastest of three short and of three long runs, and from those the difference. Play!: 1,200 fields after the first 300. The Rust ones: a long run less a short one.
- **Corrected on 2026-12-24:** an earlier version of this page timed `gskit-font`, `gskit-bigtex` and `gskit-fb` without their files. The first drew nothing, and for the last one Play! seemed seven times slower than it is.
