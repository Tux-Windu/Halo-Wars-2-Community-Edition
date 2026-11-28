# uwpshim.dll: the UWP application model (every .c here but the self-test goes in)
#
#   make -C shim   -> ../build/uwpshim.dll

SHIM_DIR := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
ROOT     := $(abspath $(SHIM_DIR)/..)
BUILD    := $(ROOT)/build
INCLUDE  := $(ROOT)/include

CC      := x86_64-w64-mingw32-gcc
OBJDUMP := x86_64-w64-mingw32-objdump

# -fno-strict-aliasing: COM/WinRT vtable casts between interface types are type punning by
# design (Wine builds with the same flag). -Wno-misleading-indentation: gcc gives up column
# tracking on the huge generated headers and would print a note per file.
CFLAGS  := -std=c11 -O2 -g -Wall -fno-strict-aliasing -Wno-misleading-indentation -I$(INCLUDE)
LDFLAGS := -shared -static-libgcc -Wl,--no-insert-timestamp
LIBS    := -luser32 -lgdi32 -lole32 -lshell32 -lshlwapi -lbcrypt -lws2_32 -loleaut32 -lcrypt32 -luuid -lruntimeobject

SRCS := $(sort $(notdir $(wildcard $(SHIM_DIR)/*.c)))
OBJS := $(patsubst %.c,$(BUILD)/shim-obj/%.o,$(SRCS))

all: $(BUILD)/uwpshim.dll

$(BUILD)/shim-obj:
	mkdir -p $@

$(BUILD)/shim-obj/%.o: $(SHIM_DIR)/%.c $(SHIM_DIR)/uwpshim_private.h $(SHIM_DIR)/system_private.h $(SHIM_DIR)/storage_private.h | $(BUILD)/shim-obj
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/uwpshim.dll: $(OBJS) $(SHIM_DIR)/uwpshim.def
	$(CC) $(LDFLAGS) -o $@ $(OBJS) $(SHIM_DIR)/uwpshim.def $(LIBS)
	$(OBJDUMP) -p $@ | grep -q "DllGetActivationFactory" || { echo "DllGetActivationFactory not exported"; exit 1; }
	@echo "built $@"

clean:
	rm -rf $(BUILD)/shim-obj $(BUILD)/uwpshim.dll

.PHONY: all clean
