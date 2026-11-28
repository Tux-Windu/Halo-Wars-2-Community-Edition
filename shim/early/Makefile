# vcruntime140_app.dll: the package-identity proxy (every export forwarded to
# vcruntime140_app_orig.dll, the game's own runtime, renamed)
#
#   make -C early              -> ../build/vcruntime140_app.dll
#   make -C early forwarders-from-dll DLL_SRC=/path/to/genuine/vcruntime140_app.dll
#                                 regenerates forwarders.def from a real runtime's exports
#
# Plain C with no C runtime (-nostdlib): it must not import any VC runtime DLL, because it
# *is* vcruntime140_app.dll. Its only import is kernel32.

EARLY   := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
ROOT    := $(abspath $(EARLY)/..)
BUILD   := $(ROOT)/build
PYTHON  ?= python3

CC      = x86_64-w64-mingw32-gcc
OBJDUMP = x86_64-w64-mingw32-objdump

# freestanding: no CRT calls, no loop->memset/memcpy pattern conversion, no stack protector
CFLAGS  = -std=c11 -O2 -g -Wall -Wextra -ffreestanding -fno-builtin \
          -fno-tree-loop-distribute-patterns -fno-stack-protector -fno-ident \
          -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00
LDFLAGS = -shared -nostdlib -static-libgcc -Wl,-e,DllMainCRTStartup -Wl,--no-insert-timestamp
LIBS    = -lkernel32 -lgcc

OBJ  := $(BUILD)/early-obj
DLL  := $(BUILD)/vcruntime140_app.dll
DEF  := $(OBJ)/vcruntime140_app.def
OBJS := $(OBJ)/identity.o $(OBJ)/sha256.o $(OBJ)/activation.o $(OBJ)/bigreserve.o

.PHONY: all verify forwarders-from-dll clean

all: $(DLL) verify

$(OBJ):
	mkdir -p $(OBJ)

$(OBJ)/%.o: $(EARLY)/%.c $(EARLY)/sha256.h $(EARLY)/early.h | $(OBJ)
	$(CC) $(CFLAGS) -c -o $@ $<

# the linker .def = generated forwarders + our own uwpident_* exports
$(DEF): $(EARLY)/forwarders.def $(EARLY)/identity.def | $(OBJ)
	cat $(EARLY)/forwarders.def > $@
	grep -v '^;' $(EARLY)/identity.def >> $@

$(DLL): $(OBJS) $(DEF)
	$(CC) $(LDFLAGS) -o $@ $(OBJS) $(DEF) $(LIBS)

# sanity: forwarders present, no VC runtime / msvcrt imports, DllMainCRTStartup is the entry
verify: $(DLL)
	@$(OBJDUMP) -p $(DLL) > $(OBJ)/vcruntime140_app.objdump
	@n=$$(grep -c 'vcruntime140_app_orig\.' $(OBJ)/vcruntime140_app.objdump); \
	 echo "verify: $$n forwarder strings to vcruntime140_app_orig.*"; test $$n -ge 60
	@! grep -i -E 'DLL Name: (vcruntime|msvcp|msvcr|ucrtbase|api-ms-win-crt)' $(OBJ)/vcruntime140_app.objdump
	@grep -q 'DLL Name: KERNEL32.dll' $(OBJ)/vcruntime140_app.objdump
	@echo "verify: OK"

forwarders-from-dll:
	test -n "$(DLL_SRC)" || { echo "usage: make forwarders-from-dll DLL_SRC=/path/to/vcruntime140_app.dll"; exit 1; }
	$(PYTHON) -I $(EARLY)/gen_forwarders.py --dll "$(DLL_SRC)" -o $(EARLY)/forwarders.def

clean:
	rm -rf $(OBJ) $(DLL)
