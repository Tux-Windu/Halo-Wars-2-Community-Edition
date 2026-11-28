# uwpshim: what goes next to a Microsoft Store (UWP) game so it runs outside the Store - on
# Windows, or under Proton. Three Windows DLLs, built with the mingw-w64 cross compiler:
#
#   shim/     uwpshim.dll           the UWP application model: the WinRT classes a Store game
#                                   asks Windows for (CoreApplication, CoreWindow, ApplicationData,
#                                   Package, the Store, Xbox Live sign-in ...) - 59 of them,
#                                   listed in shim/classes.txt
#   wrapper/  dxgi.dll              a thin DXGI in front of DXVK's (dxgi_real.dll): a UWP game asks
#                                   for a swap chain on its CoreWindow, which DXVK can't make
#   early/    vcruntime140_app.dll  package identity: forwards the real runtime's exports to
#                                   vcruntime140_app_orig.dll and, loaded before anything else of
#                                   the game's, makes Windows' package-identity calls answer as
#                                   under the Store (from the game's AppxManifest.xml)
#
#   make              -> build/{uwpshim.dll, dxgi.dll, vcruntime140_app.dll}
#   make install PREFIX=/where  -> PREFIX/lib/uwpshim/: the DLLs and classes.txt
#   make clean

ROOT   := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
BUILD  := $(ROOT)/build
PREFIX ?= /usr/local
DEST   := $(PREFIX)/lib/uwpshim

.PHONY: all install clean

all:
	$(MAKE) -C $(ROOT)/shim
	$(MAKE) -C $(ROOT)/wrapper
	$(MAKE) -C $(ROOT)/early

install: all
	mkdir -p $(DEST)
	cp $(BUILD)/uwpshim.dll $(BUILD)/dxgi.dll $(BUILD)/vcruntime140_app.dll $(ROOT)/shim/classes.txt $(DEST)/

clean:
	rm -rf $(BUILD)
