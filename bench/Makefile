# The measuring programs, built with ps2dev (PS2DEV and PS2SDK set as it asks for).
CC = mips64r5900el-ps2-elf-gcc
FLAGS = -O2 -G0 -D_EE -I$(PS2SDK)/ee/include -I$(PS2SDK)/common/include -T$(PS2SDK)/ee/startup/linkfile -L$(PS2SDK)/ee/lib
all: ee.elf ee-int.elf ee-long.elf ee-mem.elf ee-float.elf
ee.elf: ee.c
	$(CC) $(FLAGS) $< -o $@
ee-int.elf: ee.c
	$(CC) $(FLAGS) -DPART=1 $< -o $@
ee-long.elf: ee.c
	$(CC) $(FLAGS) -DPART=1 -DTIMES=10 $< -o $@
ee-mem.elf: ee.c
	$(CC) $(FLAGS) -DPART=2 $< -o $@
ee-float.elf: ee.c
	$(CC) $(FLAGS) -DPART=3 $< -o $@
