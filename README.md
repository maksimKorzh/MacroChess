# MacroChess
CLI chess engine with Winboard/Xboard support

# Features
 - Full FIDE rules
 - 3 fold repetition detection
 - 50 move rule support
 - Move validation
 - Undo moves
 - Search time/depth controls
 - Internal TXT opening book (borrowed from TSCP)
 - Built-in perft test
 - Own SDL2 based standalone GUI

# How to compile
For the console build, run:
```bash
make
```
For the SDL2 graphics build, run:
```bash
make graphics
```

On Linux, install SDL2 and the required fonts for graphics mode:
```bash
sudo apt install libsdl2-dev libsdl2-ttf-dev fonts-dejavu-core
```

On Windows, use MSYS2 and install following dependencies:
```bash
pacman -S --needed \
  mingw-w64-ucrt-x86_64-gcc \
  mingw-w64-ucrt-x86_64-make \
  mingw-w64-ucrt-x86_64-SDL2 \
  mingw-w64-ucrt-x86_64-SDL2_ttf \
  mingw-w64-ucrt-x86_64-pkgconf

pacman -S mingw-w64-ucrt-x86_64-ttf-dejavu
```

also adjust `UI_FONT_PATH` in the Makefile to point to your installed font.