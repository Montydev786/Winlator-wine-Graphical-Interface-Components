# DeskMon (C) - build with MinGW-w64.  Builds DeskMon, FileAngel (its default file manager) and the installers.
#   Linux/macOS cross-compile:  make            (needs gcc-mingw-w64 / binutils-mingw-w64)
#   Windows (MSYS2 MinGW):      make CC=gcc WINDRES=windres
SRC      := $(filter-out src/gamemode.c src/dwm.c,$(wildcard src/*.c))
CFLAGS   ?= -O2 -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wno-cast-function-type -Wno-misleading-indentation -D_UNICODE -DUNICODE
LDFLAGS  ?= -mwindows -static -static-libgcc -s
LIBS     := -luser32 -lgdi32 -lshell32 -lmsimg32 -lcomdlg32 -ladvapi32 -lkernel32

CC64      ?= x86_64-w64-mingw32-gcc
CC32      ?= i686-w64-mingw32-gcc
WINDRES64 ?= x86_64-w64-mingw32-windres
WINDRES32 ?= i686-w64-mingw32-windres

# the developer photo: put it at assets/author.png (any capitals); it is built into DeskMon.exe and FileAngel.exe
AUTHOR_PNG := $(firstword $(wildcard assets/author.png assets/Author.png author.png Author.png))

all: dist/DeskMon-x64.exe dist/DeskMon-x86.exe dist/FileAngel-x64.exe dist/FileAngel-x86.exe dist/DeskMon-Setup-x64.exe dist/DeskMon-Setup-x86.exe dist/DeskMon-Setup-x86_x64.exe

build/%-x64.o: src/%.c src/app.h src/json.h ; @mkdir -p build ; $(CC64) $(CFLAGS) -c $< -o $@
build/%-x86.o: src/%.c src/app.h src/json.h ; @mkdir -p build ; $(CC32) $(CFLAGS) -c $< -o $@
build/res-x64.o: src/winshell.rc src/winshell.manifest src/winshell.ico ; @mkdir -p build ; cd src && $(WINDRES64) winshell.rc -O coff -o ../$@
build/res-x86.o: src/winshell.rc src/winshell.manifest src/winshell.ico ; @mkdir -p build ; cd src && $(WINDRES32) winshell.rc -O coff -o ../$@

OBJ64 := $(patsubst src/%.c,build/%-x64.o,$(SRC)) build/res-x64.o
OBJ32 := $(patsubst src/%.c,build/%-x86.o,$(SRC)) build/res-x86.o

ifneq ($(AUTHOR_PNG),)
build/author-x64.rc: $(AUTHOR_PNG) ; @mkdir -p build ; printf '201 RCDATA "../$(AUTHOR_PNG)"\n' > $@
build/author-x86.rc: $(AUTHOR_PNG) ; @mkdir -p build ; printf '201 RCDATA "../$(AUTHOR_PNG)"\n' > $@
build/author-res-x64.o: build/author-x64.rc ; cd build && $(WINDRES64) author-x64.rc -O coff -o author-res-x64.o
build/author-res-x86.o: build/author-x86.rc ; cd build && $(WINDRES32) author-x86.rc -O coff -o author-res-x86.o
OBJ64 += build/author-res-x64.o
OBJ32 += build/author-res-x86.o
FA_AUTHOR := -DHAVE_AUTHOR
FileAngel/Author.png: $(AUTHOR_PNG) ; cp $< $@
FA_DEP := FileAngel/Author.png
endif

# the default settings + icons (assets/default.wsbk) are embedded as resource 202 and applied on the first run / "Reset all"
ifneq ($(wildcard assets/default.wsbk),)
build/default-x64.rc: assets/default.wsbk ; @mkdir -p build ; printf '202 RCDATA "../assets/default.wsbk"\n' > $@
build/default-x86.rc: assets/default.wsbk ; @mkdir -p build ; printf '202 RCDATA "../assets/default.wsbk"\n' > $@
build/default-res-x64.o: build/default-x64.rc ; cd build && $(WINDRES64) default-x64.rc -O coff -o default-res-x64.o
build/default-res-x86.o: build/default-x86.rc ; cd build && $(WINDRES32) default-x86.rc -O coff -o default-res-x86.o
OBJ64 += build/default-res-x64.o
OBJ32 += build/default-res-x86.o
endif

dist/DeskMon-x64.exe: $(OBJ64) ; @mkdir -p dist ; $(CC64) $(OBJ64) -o $@ $(LDFLAGS) $(LIBS)
dist/DeskMon-x86.exe: $(OBJ32) ; @mkdir -p dist ; $(CC32) $(OBJ32) -o $@ $(LDFLAGS) $(LIBS)

# ---- FileAngel: the file manager DeskMon opens folders in ----
FA_CFLAGS := -O2 -s -std=gnu11 -w -Wno-error=incompatible-pointer-types -Wno-error=int-conversion -Wno-error=implicit-function-declaration
FA_LIBS   := -lgdi32 -luser32 -lshell32 -lcomdlg32 -lcomctl32 -lole32 -luuid -lshlwapi -ladvapi32 -lmsimg32 -lwinmm -static
build/fa-x64.o: FileAngel/app.rc FileAngel/app.ico $(FA_DEP) ; @mkdir -p build ; cd FileAngel && $(WINDRES64) $(FA_AUTHOR) app.rc -O coff -o ../$@
build/fa-x86.o: FileAngel/app.rc FileAngel/app.ico $(FA_DEP) ; @mkdir -p build ; cd FileAngel && $(WINDRES32) $(FA_AUTHOR) app.rc -O coff -o ../$@
dist/FileAngel-x64.exe: FileAngel/winshell_fm.c build/fa-x64.o ; @mkdir -p dist ; $(CC64) $(FA_CFLAGS) -municode -mwindows FileAngel/winshell_fm.c build/fa-x64.o -o $@ $(FA_LIBS)
dist/FileAngel-x86.exe: FileAngel/winshell_fm.c build/fa-x86.o ; @mkdir -p dist ; $(CC32) $(FA_CFLAGS) -municode -mwindows FileAngel/winshell_fm.c build/fa-x86.o -o $@ $(FA_LIBS)

# ---- Setup (wizard, same look as FileAngel's setup): x86 only, x64 only, or both (built as 32-bit so it starts everywhere) ----
SETUP_LIBS := -lgdi32 -luser32 -lshell32 -lcomdlg32 -lcomctl32 -lole32 -luuid -lshlwapi -ladvapi32 -static
SETUP_CF   := -O2 -s -std=gnu11 -w -municode -mwindows
build/setup-x86.rc: dist/DeskMon-x86.exe dist/FileAngel-x86.exe src/winshell.ico ; @mkdir -p build ; printf '1 ICON "../src/winshell.ico"\n101 RCDATA "../dist/DeskMon-x86.exe"\n111 RCDATA "../dist/FileAngel-x86.exe"\n' > $@
build/setup-x64.rc: dist/DeskMon-x64.exe dist/FileAngel-x64.exe src/winshell.ico ; @mkdir -p build ; printf '1 ICON "../src/winshell.ico"\n102 RCDATA "../dist/DeskMon-x64.exe"\n112 RCDATA "../dist/FileAngel-x64.exe"\n' > $@
build/setup-both.rc: dist/DeskMon-x86.exe dist/DeskMon-x64.exe dist/FileAngel-x86.exe dist/FileAngel-x64.exe src/winshell.ico ; @mkdir -p build ; printf '1 ICON "../src/winshell.ico"\n101 RCDATA "../dist/DeskMon-x86.exe"\n102 RCDATA "../dist/DeskMon-x64.exe"\n111 RCDATA "../dist/FileAngel-x86.exe"\n112 RCDATA "../dist/FileAngel-x64.exe"\n' > $@
build/setup-res-x86.o: build/setup-x86.rc ; cd build && $(WINDRES32) setup-x86.rc -O coff -o setup-res-x86.o
build/setup-res-x64.o: build/setup-x64.rc ; cd build && $(WINDRES64) setup-x64.rc -O coff -o setup-res-x64.o
build/setup-res-both.o: build/setup-both.rc ; cd build && $(WINDRES32) setup-both.rc -O coff -o setup-res-both.o
dist/DeskMon-Setup-x86.exe: src/setup/setup.c build/setup-res-x86.o ; @mkdir -p dist ; $(CC32) $(SETUP_CF) src/setup/setup.c build/setup-res-x86.o -o $@ $(SETUP_LIBS)
dist/DeskMon-Setup-x64.exe: src/setup/setup.c build/setup-res-x64.o ; @mkdir -p dist ; $(CC64) $(SETUP_CF) src/setup/setup.c build/setup-res-x64.o -o $@ $(SETUP_LIBS)
dist/DeskMon-Setup-x86_x64.exe: src/setup/setup.c build/setup-res-both.o ; @mkdir -p dist ; $(CC32) $(SETUP_CF) src/setup/setup.c build/setup-res-both.o -o $@ $(SETUP_LIBS)

# Native build on Windows/MSYS2: DeskMon only
native: CC64 := $(CC)
native: WINDRES64 := windres
native: dist/DeskMon-x64.exe

clean: ; rm -rf build dist FileAngel/Author.png
.PHONY: all native clean
