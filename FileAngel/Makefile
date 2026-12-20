# FileAngel - Makefile for Linux / WSL / macOS with the MinGW-w64 cross compilers
#   sudo apt install gcc-mingw-w64 binutils-mingw-w64 make
#   make          -> out/FileAngel_x86.exe and out/FileAngel_x64.exe
#   make setup    -> also the three installers (x86 only, x64 only, x86+x64)
#   make debug    -> programs with debug info (no optimisation, not stripped)
#   make clean
# (On Windows use build_all.bat instead - see HOW_TO_BUILD_IN_VSCODE.txt)
AUTHOR_DEF = $(if $(wildcard Author.png),-DHAVE_AUTHOR,)
OPT ?= -O2 -s
CFLAGS = $(OPT) -std=gnu11 -w -Wno-error=incompatible-pointer-types -Wno-error=int-conversion -Wno-error=implicit-function-declaration
LIBS = -lgdi32 -luser32 -lshell32 -lcomdlg32 -lcomctl32 -lole32 -luuid -lshlwapi -ladvapi32 -lmsimg32 -lwinmm -static
SETUP_LIBS = -lgdi32 -luser32 -lshell32 -lcomdlg32 -lcomctl32 -lole32 -luuid -lshlwapi -ladvapi32 -static
X86 = i686-w64-mingw32
X64 = x86_64-w64-mingw32

all: out/FileAngel_x86.exe out/FileAngel_x64.exe
setup: all out/FileAngel_Setup_x86.exe out/FileAngel_Setup_x64.exe out/FileAngel_Setup_x86_x64.exe
debug:
	$(MAKE) OPT="-O0 -g" all

out:
	mkdir -p out

app_x86.o: app.rc app.ico
	$(X86)-windres $(AUTHOR_DEF) app.rc -O coff -o $@
app_x64.o: app.rc app.ico
	$(X64)-windres $(AUTHOR_DEF) app.rc -O coff -o $@

out/FileAngel_x86.exe: winshell_fm.c app_x86.o | out
	$(X86)-gcc $(CFLAGS) -municode -mwindows winshell_fm.c app_x86.o -o $@ $(LIBS)
out/FileAngel_x64.exe: winshell_fm.c app_x64.o | out
	$(X64)-gcc $(CFLAGS) -municode -mwindows winshell_fm.c app_x64.o -o $@ $(LIBS)

payload_x86.exe: out/FileAngel_x86.exe
	cp $< $@
payload_x64.exe: out/FileAngel_x64.exe
	cp $< $@

# three installers: only the 32-bit program, only the 64-bit program, both (built as a 32-bit exe so it also starts on 32-bit Windows)
setup_x86.o: setup.rc app.ico payload_x86.exe
	$(X86)-windres -DONLY_X86 setup.rc -O coff -o $@
setup_x64.o: setup.rc app.ico payload_x64.exe
	$(X64)-windres -DONLY_X64 setup.rc -O coff -o $@
setup_x86_x64.o: setup.rc app.ico payload_x86.exe payload_x64.exe
	$(X86)-windres -DBOTH setup.rc -O coff -o $@

out/FileAngel_Setup_x86.exe: setup.c setup_x86.o | out
	$(X86)-gcc $(CFLAGS) -municode -mwindows setup.c setup_x86.o -o $@ $(SETUP_LIBS)
out/FileAngel_Setup_x64.exe: setup.c setup_x64.o | out
	$(X64)-gcc $(CFLAGS) -municode -mwindows setup.c setup_x64.o -o $@ $(SETUP_LIBS)
out/FileAngel_Setup_x86_x64.exe: setup.c setup_x86_x64.o | out
	$(X86)-gcc $(CFLAGS) -municode -mwindows setup.c setup_x86_x64.o -o $@ $(SETUP_LIBS)

clean:
	rm -rf out payload_*.exe app_*.o setup_*.o

.PHONY: all setup debug clean
