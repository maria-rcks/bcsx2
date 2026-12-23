# Built with ps2dev (PS2DEV and PS2SDK set as it asks for).
CC = mips64r5900el-ps2-elf-gcc
FLAGS = -O2 -G0 -D_EE -Wall -I$(PS2SDK)/ee/include -I$(PS2SDK)/common/include -T$(PS2SDK)/ee/startup/linkfile -L$(PS2SDK)/ee/lib
all: calls.elf
calls.elf: calls.c
	$(CC) $(FLAGS) $< -o $@
