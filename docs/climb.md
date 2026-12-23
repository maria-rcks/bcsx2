# The climb of the software renderer

Every change has to leave all recordings and 40 tapes of random commands bit for bit the same as `bcsx2 play --simple`, which draws one pixel at a time. Times are the fastest of several runs of `bcsx2 play --times N TAPE` on a shared 4-core AMD EPYC machine, old and new in turn. One tape is 61 fields.

No opponent has been measured yet.

## Kept

| Change | Before and after |
|---|---|
| Collect a primitive's pixels and run each step over all of them, with 8 at a time in vectors | teapot 415 to 223 ms, textured cube 501 to 143, gsKit `basic` 693 to 178, `fb` 1298 to 401. 1,000 small plain sprites per field got slower: 281 to 412 |

## Tried and undone
