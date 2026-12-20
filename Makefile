CC = gcc
CFLAGS = -O3 -fexpensive-optimizations
TARGET = MacroChess
SOURCE = MacroChess.c
UI_FONT_PATH=/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf

# on Windows use this path
# UI_FONT_PATH=C:/msys64/ucrt64/share/fonts/TTF/DejaVuSans.ttf

.PHONY: all graphics clean

all:
	$(CC) -Wall $(CFLAGS) $(SOURCE) -o $(TARGET)

graphics:
	$(CC) $(CFLAGS) -DGRAPHICS -DUI_FONT_PATH='"$(UI_FONT_PATH)"' -o $(TARGET) $(SOURCE) $$(sdl2-config --cflags --libs) -lSDL2_ttf

clean:
	rm -f $(TARGET)