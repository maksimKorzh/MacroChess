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

# How to compile it?
**gcc -Wall -O3 -fexpensive-optimizations MacroChess.c -o MacroChess**