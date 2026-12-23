# Numbers

Microseconds for one picture, without the start, on a MacBook Air with M2 on 2026-12-23. The Mac was in use, with a load of about 4. bcsx2: the fastest of three runs. Play!: the better of two, one at double resolution. bcsx2 is commit ab86e41, Play! its own build of commit fcca0c4a.

| program | bcsx2, processor | bcsx2, graphics card | Play! | bcsx2, double resolution | Play!, double resolution |
|---|---|---|---|---|---|
| gskit-alpha | 341 | **110** | 232 | 704 | 415 |
| gskit-basic | 453 | **112** | 239 | 858 | 306 |
| gskit-bigtex | 405 | **103** | 599 | **561** | 770 |
| gskit-clut | 1,031 | 290 | 253 | 1,153 | 474 |
| gskit-clutcsm | 1,125 | **201** | 213 | 1,268 | 396 |
| gskit-fb | 1,017 | **219** | 6,869 | **947** | 7,012 |
| gskit-font | 18 | **52** | 242 | **89** | 268 |
| sdk-draw-cube | 138 | **12** | 221 | **9** | 262 |
| sdk-draw-texture | 149 | **13** | 226 | **11** | 274 |
| sdk-draw-vu1 | 688 | **622** | 883 | **637** | 938 |

Bold is where bcsx2 on the graphics card is ahead: 9 of 10 at normal resolution, 6 of 10 at double. The programs are examples of gsKit and of the free PS2 SDK. They are small, so this says little about games.

`dungeon_game` and `sdk-draw-teapot` stood still in Play! after 2 pictures and 1. bcsx2 runs 600 pictures of them in 0.47 s and 3.0 s.

| memory, MB | bcsx2 | Play! |
|---|---|---|
| gskit-bigtex | 222 | 264 |
| sdk-draw-vu1 | 53 | 233 |

## The others

PCSX2 2.8.2 doesn't start without the BIOS of a console, so it has no times here. Its Mac app is 115 MB and made for Intel processors, bcsx2's is 2.5 MB. ARMSX2 has no version for the Mac.
