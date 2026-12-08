CC = clang
LD = ld.lld
OO = $(OO_PS4_TOOLCHAIN)
GH = $(GOLDHEN_SDK)
HOST_FLAGS = -std=c11 -D_POSIX_C_SOURCE=200809L -D_DARWIN_C_SOURCE -Wall -Wextra -Werror -O2
PS4_FLAGS = -std=c11 --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -DBX_PS4 -O2 -Wall -Wextra -Werror -isysroot $(OO) -isystem $(OO)/include
UNAME_S := $(shell uname -s)
FSELF_OS := $(if $(filter Darwin,$(UNAME_S)),macos,linux)
FSELF ?= $(firstword $(wildcard $(OO)/bin/$(FSELF_OS)/create-fself $(OO)/bin/$(FSELF_OS)/create-fself-macos))
.PHONY: host ps4 check-sdk clean
host:
	mkdir -p build
	$(CC) $(HOST_FLAGS) source/bridge.c source/main.c -o build/bx-relay
check-sdk:
	@test -n "$(OO)" -a -d "$(OO)/include" || (echo 'Set OO_PS4_TOOLCHAIN to the OpenOrbis toolchain'; exit 1)
	@test -f "$(GH)/build/crtprx.o" || (echo 'Build GoldHEN_Plugins_SDK first and set GOLDHEN_SDK'; exit 1)
	@test -n "$(FSELF)" -a -x "$(FSELF)" || (echo 'Set FSELF to the OpenOrbis create-fself executable'; exit 1)
ps4: check-sdk
	mkdir -p build
	$(CC) $(PS4_FLAGS) -c source/bridge.c -o build/bridge.o
	$(CC) $(PS4_FLAGS) -c source/main.c -o build/main.o
	$(CC) $(PS4_FLAGS) -c source/power.c -o build/power.o
	$(LD) -m elf_x86_64 -pie --script $(OO)/link.x -e _init --eh-frame-hdr $(GH)/build/crtprx.o build/bridge.o build/main.o build/power.o -L$(OO)/lib -lSceLibcInternal -lkernel -lSceNet -lSceHttp -lSceSsl -lSceSysmodule -o build/bx-mine.elf
	OO_PS4_TOOLCHAIN="$(OO)" "$(FSELF)" -in=build/bx-mine.elf -out=build/bx-mine.oelf --lib=build/bx-mine.prx --paid 0x3800000000000011
clean:
	rm -f build/bx-relay build/bridge.o build/main.o build/bx-mine.elf build/bx-mine.oelf build/bx-mine.prx
