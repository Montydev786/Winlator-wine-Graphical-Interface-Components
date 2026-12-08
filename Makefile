# WinShell (C port) - build with MinGW-w64
#   Linux/macOS cross-compile:  make            (needs gcc-mingw-w64-x86-64 / -i686)
#   Windows (MSYS2 MinGW):      make CC=gcc WINDRES=windres
SRC      := $(filter-out src/gamemode.c src/dwm.c,$(wildcard src/*.c))      # stale files from older versions are ignored
CFLAGS   ?= -O2 -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wno-cast-function-type -Wno-misleading-indentation -D_UNICODE -DUNICODE
LDFLAGS  ?= -mwindows -static -static-libgcc -s
LIBS     := -luser32 -lgdi32 -lshell32 -lmsimg32 -lcomdlg32 -ladvapi32 -lkernel32

CC64      ?= x86_64-w64-mingw32-gcc
CC32      ?= i686-w64-mingw32-gcc
WINDRES64 ?= x86_64-w64-mingw32-windres
WINDRES32 ?= i686-w64-mingw32-windres

all: dist/WinShell-x64.exe dist/WinShell-x86.exe dist/WinShell-Setup-x64.exe dist/WinShell-Setup-x86.exe

build/%-x64.o: src/%.c src/app.h src/json.h ; @mkdir -p build ; $(CC64) $(CFLAGS) -c $< -o $@
build/%-x86.o: src/%.c src/app.h src/json.h ; @mkdir -p build ; $(CC32) $(CFLAGS) -c $< -o $@
build/res-x64.o: src/winshell.rc src/winshell.manifest src/winshell.ico ; @mkdir -p build ; cd src && $(WINDRES64) winshell.rc -O coff -o ../$@
build/res-x86.o: src/winshell.rc src/winshell.manifest src/winshell.ico ; @mkdir -p build ; cd src && $(WINDRES32) winshell.rc -O coff -o ../$@

OBJ64 := $(patsubst src/%.c,build/%-x64.o,$(SRC)) build/res-x64.o
OBJ32 := $(patsubst src/%.c,build/%-x86.o,$(SRC)) build/res-x86.o

# the developer photo is embedded as resource 201 when assets/author.png exists
ifneq ($(wildcard assets/author.png),)
build/author-x64.rc: assets/author.png ; @mkdir -p build ; printf '201 RCDATA "../assets/author.png"\n' > $@
build/author-x86.rc: assets/author.png ; @mkdir -p build ; printf '201 RCDATA "../assets/author.png"\n' > $@
build/author-res-x64.o: build/author-x64.rc ; cd build && $(WINDRES64) author-x64.rc -O coff -o author-res-x64.o
build/author-res-x86.o: build/author-x86.rc ; cd build && $(WINDRES32) author-x86.rc -O coff -o author-res-x86.o
OBJ64 += build/author-res-x64.o
OBJ32 += build/author-res-x86.o
endif

dist/WinShell-x64.exe: $(OBJ64) ; @mkdir -p dist ; $(CC64) $(OBJ64) -o $@ $(LDFLAGS) $(LIBS)
dist/WinShell-x86.exe: $(OBJ32) ; @mkdir -p dist ; $(CC32) $(OBJ32) -o $@ $(LDFLAGS) $(LIBS)

# Setup (installer): one exe that embeds WinShell as resource 200 and installs it like a normal Windows program
SETUP_LIBS := -luser32 -lgdi32 -lshell32 -ladvapi32 -lkernel32
SETUP_LD   := -mwindows -static -static-libgcc -s
build/setup-x64.rc: dist/WinShell-x64.exe src/winshell.ico src/winshell.manifest ; @mkdir -p build ; printf '1 24 "../src/winshell.manifest"\n100 ICON "../src/winshell.ico"\n200 RCDATA "../dist/WinShell-x64.exe"\n' > $@
build/setup-x86.rc: dist/WinShell-x86.exe src/winshell.ico src/winshell.manifest ; @mkdir -p build ; printf '1 24 "../src/winshell.manifest"\n100 ICON "../src/winshell.ico"\n200 RCDATA "../dist/WinShell-x86.exe"\n' > $@
build/setup-res-x64.o: build/setup-x64.rc ; cd build && $(WINDRES64) setup-x64.rc -O coff -o setup-res-x64.o
build/setup-res-x86.o: build/setup-x86.rc ; cd build && $(WINDRES32) setup-x86.rc -O coff -o setup-res-x86.o
dist/WinShell-Setup-x64.exe: src/setup/setup.c build/setup-res-x64.o ; @mkdir -p dist ; $(CC64) $(CFLAGS) src/setup/setup.c build/setup-res-x64.o -o $@ $(SETUP_LD) $(SETUP_LIBS)
dist/WinShell-Setup-x86.exe: src/setup/setup.c build/setup-res-x86.o ; @mkdir -p dist ; $(CC32) $(CFLAGS) src/setup/setup.c build/setup-res-x86.o -o $@ $(SETUP_LD) $(SETUP_LIBS)

# Native build on Windows/MSYS2: single exe
native: CC64 := $(CC)
native: WINDRES64 := windres
native: dist/WinShell-x64.exe

clean: ; rm -rf build dist
.PHONY: all native clean
