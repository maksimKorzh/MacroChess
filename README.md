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

# How to compile it?
Use
    make
for console build or
    make graphics**
for SDL2 one, both are Winboard/Xboard compatible, for graphics mode on Linux you may want to
install SDL2
    sudo apt install libsdl2-dev libsdl2-ttf-dev fonts-dejavu-core 
on windows you probably want to alter **UI_FONT_PATH** in Makefile.

# How to compile
For the console build, run:
```bash
make
```
For the SDL2 graphics build, run:
```bash
make graphics
```
Both builds are Winboard/Xboard compatible.

On Linux, install SDL2 and the required fonts for graphics mode:
```bash
sudo apt install libsdl2-dev libsdl2-ttf-dev fonts-dejavu-core
```
On Windows, you may need to adjust `UI_FONT_PATH` in the Makefile to point to your installed font.