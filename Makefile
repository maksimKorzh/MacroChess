CC = gcc
CFLAGS = -O3 -fexpensive-optimizations
TARGET = MacroChess
SOURCE = MacroChess.c

.PHONY: all graphics clean

all:
	$(CC) -Wall $(CFLAGS) $(SOURCE) -o $(TARGET)

graphics:
	$(CC) $(CFLAGS) -DGRAPHICS -o $(TARGET) $(SOURCE) $$(sdl2-config --cflags --libs) -lSDL2_ttf

clean:
	rm -f $(TARGET)