# Climbing: the main processor

What was tried to make its translated code faster, and what it brought. The graphics and vector parts keep their own lists. Measured on a cloud machine with 4 cores of an AMD EPYC 9555P, middle of 9 runs, whole program with its start. Two runs of the same program differ by about 3%.

| Tried | Row | Before | After | Kept |
|---|---|---|---|---|
| Starting point (`bench/ee-float.elf`) | floats | | 85.8 million cycles | |
| Cut the operands of a sum without a branch, both alike, instead of finding the smaller one first | floats | 85.8 | 78.5 | yes |
| Test a result for "too large" and "too small" with one comparison | floats | 78.5, 279.8 million instructions | 78.6, 262.1 million instructions | yes: no faster, but less code |

What the time goes into now: it is spread evenly over the inlined float code. No single place stands out. Fewer checks per operation would need a proof for a whole block that nothing in it reaches a limit.
