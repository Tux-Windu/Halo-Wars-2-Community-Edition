# dxgi.dll: CreateSwapChainForCoreWindow on top of the real DXGI's CreateSwapChainForHwnd
#
#   make -C wrapper   -> ../build/dxgi.dll
#
# mingw-w64 g++ to compile, gcc to link: no libstdc++ (it has its own new and delete), no VC
# runtime; only mingw's dxgi headers are used.

WRAPPER_DIR := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
ROOT        := $(abspath $(WRAPPER_DIR)/..)
BUILD       := $(ROOT)/build

CXX     := x86_64-w64-mingw32-g++
CC      := x86_64-w64-mingw32-gcc
OBJDUMP := x86_64-w64-mingw32-objdump

CXXFLAGS := -std=c++17 -O2 -g -Wall -Wextra -fno-strict-aliasing -fno-exceptions -fno-rtti
LDFLAGS  := -shared -static-libgcc -Wl,--no-insert-timestamp -Wl,--enable-stdcall-fixup
LIBS     := -lkernel32 -luser32 -luuid

DLL := $(BUILD)/dxgi.dll

.PHONY: all clean

all: $(DLL)

$(BUILD)/wrapper-obj:
	mkdir -p $@

$(BUILD)/wrapper-obj/dxgi_wrapper.o: $(WRAPPER_DIR)/dxgi_wrapper.cpp | $(BUILD)/wrapper-obj
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(DLL): $(BUILD)/wrapper-obj/dxgi_wrapper.o $(WRAPPER_DIR)/dxgi.def
	$(CC) $(LDFLAGS) -o $@ $(BUILD)/wrapper-obj/dxgi_wrapper.o $(WRAPPER_DIR)/dxgi.def $(LIBS)
	@$(OBJDUMP) -p $@ | grep -q 'CreateDXGIFactory2' || { echo "CreateDXGIFactory2 not exported"; exit 1; }
	@$(OBJDUMP) -p $@ | grep -q 'DXGIGetDebugInterface1' || { echo "DXGIGetDebugInterface1 not exported"; exit 1; }
	@$(OBJDUMP) -p $@ | grep -q 'Forwarder RVA' && { echo "a forwarder is left (it would need dxgi_real.dll)"; exit 1; } || true
	@$(OBJDUMP) -p $@ | grep 'DLL Name' | grep -qiE 'vcruntime|msvcp|ucrtbase|api-ms-win-crt' && { echo "unexpected VC runtime import"; exit 1; } || true
	@echo "built $@"

clean:
	rm -rf $(BUILD)/wrapper-obj $(DLL)
