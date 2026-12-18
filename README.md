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
 - Optional SDL2 graphic board

# How to compile it?
Use **make** for console build or **make graphics** for SDL2 one,
both are Winboard/Xboard compatible, for graphics mode you may want to alter
UI_FONT_PATH in Makefile.