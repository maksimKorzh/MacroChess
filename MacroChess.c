#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <time.h>
#ifdef WIN64
  #ifndef GRAPHICS
    #include "windows.h"
  #endif
#else
  #include "sys/time.h"
#endif

typedef struct { int src, dst, capSq, pce, capPce, prom, score; } Move;
typedef struct { Move moves[512]; int count; } MList;
typedef struct { Move move; int side, ep, castle, fifty, hash; } Game;
Game game[1024]; int side, ep, castle, fifty, hash, nodes, gamePly;
int board[128], kingSq[2], hashPiece[2][7][120], offsets[7][8] = {{ 0 },
{ -16, -1, 16, 1,-17, -15, 17, 15 }, { 15, 16, 17 }, { -33, -31, 33, 31,
-18, -14, 18, 14 }, { -17, -15, 17, 15 }, {-16, -1, 16, 1 }, { -16, -1, 16, 1,
-17, -15, 17, 15 }}, material[] = { 0, 0, 100, 320, 330, 500, 900 }, pst[128],
pvLength[64], histScores[15][128], hashSide, force, tick, stop, sd = 63, flip,
st=1000, cli=1, post; Move pvTable[64][64], killMoves[2][64]; FILE *bookFile;

#ifdef GRAPHICS
  #ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <windows.h>
  #endif
  #include <SDL.h>
  #include <SDL_ttf.h>
  #ifndef _WIN32
    #include <sys/select.h>
  #endif
  #include <unistd.h>
  #define printf ui_print
  #define UI_WIDTH       720
  #define UI_HEIGHT      (UI_WIDTH + (UI_WIDTH / 8 / 5) + 12)
  #define UI_FONT_SIZE   64
  #ifndef UI_FONT_PATH
    #define UI_FONT_PATH   "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
  #endif
  
  static SDL_Window *ui_window;
  static SDL_Renderer *ui_renderer;
  static TTF_Font *ui_font;
  static SDL_Texture *ui_pieces[15];
  static int ui_open = 0;
  static char ui_input[256] = "";
  static int ui_selected_square = -1;
  static int ui_last_from = -1;
  static int ui_last_to = -1;
  
  static void ui_square_to_coord(int sq, char *out) {
    out[0] = 'a' + (sq & 7);
    out[1] = '8' - (sq >> 4);
    out[2] = '\0';
  }
  
  static void ui_highlight(SDL_Rect square) {
    for (int i = 0; i < 3; i++) {
      SDL_Rect r = square;
      r.x += i;
      r.y += i;
      r.w -= i * 2;
      r.h -= i * 2;
      SDL_RenderDrawRect(ui_renderer, &r);
    }
  }

  static int ui_mouse_square(int x, int y) {    
    int width, height;
    SDL_GetWindowSize(ui_window, &width, &height);
    int cell = width / 8;
    while (cell > 0) {
      int fontSize = cell / 5;
      if (fontSize < 10) fontSize = 10;
      if (cell * 8 + fontSize + 12 <= height) break;
      cell--;
    } int bx = (width - cell * 8) / 2;
    if (x < bx || x >= bx + cell * 8 ||
    y < 0 || y >= cell * 8) return -1;
    int col = (x - bx) / cell;
    int row = y / cell;
    int file = flip ? 7 - col : col;
    int rank = flip ? 7 - row : row;
    return rank * 16 + file;
  }
  
  static void ui_draw(void) {
    if (!ui_open) { return; } int width, height;
    SDL_GetWindowSize(ui_window, &width, &height);
    int cell = width / 8;
    while (cell > 0) {
      int fontSize = cell / 5;
      if (fontSize < 10) fontSize = 10;
      int requiredHeight = cell * 8 + fontSize + 12;
      if (requiredHeight <= height) break;
      cell--;
    } int consoleFontSize = cell / 5;
    if (consoleFontSize < 10) consoleFontSize = 10;
    int consoleInputHeight = consoleFontSize + 12;
    int bx = (width - cell * 8) / 2;
    int by = 0;
    int pieceFontSize = cell * 0.85;
    int coordSize = cell / 5;
    if (coordSize < 8) coordSize = 8;
    int consoleX = bx;
    int consoleY = by + cell * 8;
    int consoleWidth = cell * 8;
    if ((SDL_GetWindowFlags(ui_window) & SDL_WINDOW_MAXIMIZED)
      != SDL_WINDOW_MAXIMIZED) {
      SDL_SetWindowSize(
          ui_window,
          width > cell * 8 ? cell * 8 : width,
          height > cell * 8 + consoleInputHeight
              ? cell * 8 + consoleInputHeight
              : height
      ); SDL_SetWindowMinimumSize(ui_window, 40 * 8, 40 * 8 + consoleInputHeight);
    } if (coordSize < 8) coordSize = 8;
    static int lastPieceFontSize = 0;
    if (pieceFontSize != lastPieceFontSize) {
      char *piece_symbols[15] = {
        "", "♚", "♟", "♞", "♝", "♜", "♛",
        "", "", "♚", "♟", "♞", "♝", "♜", "♛"
      }; for (int i = 0; i < 15; i++) {
        if (ui_pieces[i]) {
          SDL_DestroyTexture(ui_pieces[i]);
          ui_pieces[i] = NULL;
        }
      } TTF_Font *pieceFont = TTF_OpenFont(UI_FONT_PATH, pieceFontSize);
      if (pieceFont) {
        for (int i = 1; i < 15; i++) {
          if (i == 7 || i == 8) continue;
          SDL_Color color = i < 8
            ? (SDL_Color){0, 0, 0, 255}
            : (SDL_Color){255, 255, 255, 255};
          SDL_Surface *surface = TTF_RenderUTF8_Blended(
              pieceFont, piece_symbols[i], color
          ); if (surface) {
            ui_pieces[i] = SDL_CreateTextureFromSurface(
                ui_renderer, surface
            ); SDL_FreeSurface(surface);
          }
        } TTF_CloseFont(pieceFont);
        lastPieceFontSize = pieceFontSize;
      }
    } TTF_Font *coordFont = TTF_OpenFont(UI_FONT_PATH, coordSize);
    SDL_SetRenderDrawColor(ui_renderer, 0, 0, 0, 255);
    SDL_RenderClear(ui_renderer);
    for (int row = 0; row < 8; row++) {
      for (int col = 0; col < 8; col++) {
        int file, rank; if (flip) {
          file = 8 - 1 - col;
          rank = 8 - 1 - row;
        } else { file = col; rank = row; }
        int sq = rank * 16 + file; if ((rank + file) & 1)
        SDL_SetRenderDrawColor(ui_renderer, 181, 136, 99, 255);
        else SDL_SetRenderDrawColor(ui_renderer, 240, 217, 181, 255);
        SDL_Rect square = { bx + col * cell, by + row * cell, cell, cell };
        SDL_RenderFillRect(ui_renderer, &square);
        if (sq == ui_last_from || sq == ui_last_to) {
          SDL_SetRenderDrawColor(ui_renderer, 95, 85, 75, 255);
          ui_highlight(square);
        } if (sq == ui_selected_square) {
          SDL_SetRenderDrawColor(ui_renderer, 95, 85, 75, 255);
          ui_highlight(square);
        } if (coordFont) {
          SDL_Color coordColor;
          if ((rank + file) & 1) coordColor = (SDL_Color){ 240, 217, 181, 255 };
          else coordColor = (SDL_Color){ 181, 136, 99, 255 };
          char label[2]; if (row == 7) {
            label[0] = 'a' + file;
            label[1] = '\0';
            SDL_Surface *surface = TTF_RenderText_Blended(
              coordFont, label, coordColor
            ); if (surface) {
              SDL_Texture *text = SDL_CreateTextureFromSurface(
                ui_renderer, surface
              ); SDL_Rect pos = {
                square.x + cell - surface->h,
                square.y + cell - surface->h - 3,
                surface->w, surface->h
              }; SDL_RenderCopy(ui_renderer, text, NULL, &pos);
              SDL_DestroyTexture(text);
              SDL_FreeSurface(surface);
            }
          } if (col == 0) {
            label[0] = '8' - rank; label[1] = '\0';
            SDL_Surface *surface = TTF_RenderText_Blended(
              coordFont, label, coordColor
            ); if (surface) {
              SDL_Texture *text = SDL_CreateTextureFromSurface(
                ui_renderer, surface
              ); SDL_Rect pos = {
                  square.x + 4, square.y + 2,
                  surface->w, surface->h
              }; SDL_RenderCopy(ui_renderer, text, NULL, &pos);
              SDL_DestroyTexture(text);
              SDL_FreeSurface(surface);
            }
          }
        } int piece = board[sq] & 15;
        if (piece == 0 || piece == 7 || piece == 8 || piece >= 15) continue;
        SDL_Texture *texture = ui_pieces[piece];
        if (!texture) { continue; }int tw, th;
        SDL_QueryTexture(texture, NULL, NULL, &tw, &th);
        SDL_Rect dst = {
            bx + col * cell + (cell - tw) / 2,
            by + row * cell + (cell - th) / 2,
            tw, th
        }; if (piece & 8) {
          SDL_Rect outline = dst;
          SDL_SetTextureColorMod(ui_pieces[piece], 35, 35, 35);
          outline.x -= 2;
          SDL_RenderCopy(ui_renderer, ui_pieces[piece], NULL, &outline);
          outline.x += 4;
          SDL_RenderCopy(ui_renderer, ui_pieces[piece], NULL, &outline);
          outline.x -= 2; outline.y -= 2;
          SDL_RenderCopy(ui_renderer, ui_pieces[piece], NULL, &outline);
          outline.y += 4;
          SDL_RenderCopy(ui_renderer, ui_pieces[piece], NULL, &outline);
          SDL_SetTextureColorMod(ui_pieces[piece], 255, 255, 255);
        } SDL_RenderCopy(ui_renderer, ui_pieces[piece], NULL, &dst);
      }
    } if (coordFont) TTF_CloseFont(coordFont);
    SDL_SetRenderDrawColor(ui_renderer, 111, 66, 29, 255);
    SDL_Rect inputRect = {
        consoleX,
        consoleY,
        consoleWidth,
        consoleInputHeight
    }; SDL_RenderFillRect(ui_renderer, &inputRect);
    char displayText[sizeof(ui_input) + 2];
    snprintf(displayText, sizeof(displayText), "> %s", ui_input);
    TTF_Font *consoleFont = TTF_OpenFont(UI_FONT_PATH, consoleFontSize);
    if (consoleFont) {
      SDL_Color textColor = {240, 217, 181, 255};
      SDL_Surface *surface = TTF_RenderUTF8_Blended(
        consoleFont, displayText, textColor
      ); if (surface) {
        SDL_Texture *texture = SDL_CreateTextureFromSurface(
          ui_renderer, surface
        ); SDL_Rect textRect = {
          consoleX + 4,
          consoleY + (consoleInputHeight - surface->h) / 2,
          surface->w,
          surface->h
        }; if (texture) {
          SDL_RenderCopy(ui_renderer, texture, NULL, &textRect);
          SDL_DestroyTexture(texture);
        } if (SDL_IsTextInputActive()) {
          SDL_SetRenderDrawColor(ui_renderer, 240, 217, 181, 255);
          SDL_Rect cursorRect = {
            textRect.x + surface->w,
            textRect.y,
            8,
            surface->h
          }; SDL_RenderFillRect(ui_renderer, &cursorRect);
          SDL_FreeSurface(surface);
        }
      }
    } if (consoleFont) TTF_CloseFont(consoleFont);
    SDL_RenderPresent(ui_renderer);
  }

  static void ui_events(void) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) if (event.type == SDL_QUIT) ui_open = 0;
    if (ui_open) ui_draw();
  }

  static void ui_init(void) {
    SDL_Init(SDL_INIT_VIDEO);
    TTF_Init();
    ui_window = SDL_CreateWindow(
      "MacroChess",
      SDL_WINDOWPOS_CENTERED,
      SDL_WINDOWPOS_CENTERED,
      UI_WIDTH,
      UI_HEIGHT,
      SDL_WINDOW_RESIZABLE
    ); ui_renderer = SDL_CreateRenderer(
      ui_window, -1, SDL_RENDERER_ACCELERATED
    );
    if (!ui_window || !ui_renderer) {
      fprintf(stderr, "SDL error: %s\n", SDL_GetError());
      exit(1);
    } ui_open = 1;
  }
  
  static char *ui_getline(char *buffer, int size) {
    int pos = 0; buffer[0] = '\0';
    SDL_StartTextInput();
    ui_draw();
    while (ui_open) {
      SDL_Event event;
      if (!SDL_WaitEventTimeout(&event, 16)) continue;
      if (event.type == SDL_QUIT) {
        ui_open = 0;
      } else if (event.type == SDL_MOUSEBUTTONDOWN &&
         event.button.button == SDL_BUTTON_LEFT) {
        int sq = ui_mouse_square(
          event.button.x,
          event.button.y
        ); if (sq >= 0) {
          if (ui_selected_square < 0) {
            if (board[sq] != 0) ui_selected_square = sq;
          } else {
            int from = ui_selected_square;
            int to = sq; if (board[sq] != 0 &&
               ((board[sq] ^ board[ui_selected_square]) & 8) == 0) {
              ui_selected_square = sq;
              ui_draw();
              continue;
            } ui_selected_square = -1;
            char move[5];
            ui_square_to_coord(from, move);
            ui_square_to_coord(to, move + 2);
            move[4] = '\0'; snprintf(buffer, size, "%s\n", move);
            SDL_StopTextInput();
            return buffer;
          } ui_draw();
        }
      } else if (event.type == SDL_MOUSEWHEEL && event.wheel.y > 0) {
        snprintf(buffer, size, "undo\n");
        SDL_StopTextInput();
        return buffer;
      } else if (event.type == SDL_TEXTINPUT) {
        int len = strlen(event.text.text);
        if (pos + len < size - 1) {
          memcpy(buffer + pos, event.text.text, len);
          pos += len;
          buffer[pos] = '\0';
          SDL_strlcpy(ui_input, buffer, sizeof(ui_input));
          ui_draw();
        }
      } else if (event.type == SDL_KEYDOWN) {
        if (event.key.keysym.sym == SDLK_RETURN ||
            event.key.keysym.sym == SDLK_KP_ENTER) {
          buffer[pos++] = '\n';
          buffer[pos] = '\0';
          ui_input[0] = '\0';
          ui_draw();
          SDL_StopTextInput();
          return buffer;
        } else if (event.key.keysym.sym == SDLK_BACKSPACE && pos > 0) {
          do { pos--; } while (pos > 0 &&
              ((unsigned char)buffer[pos] & 0xC0) == 0x80);
          buffer[pos] = '\0';
          SDL_strlcpy(ui_input, buffer, sizeof(ui_input));
          ui_draw();
        } else if (event.key.keysym.sym == SDLK_ESCAPE) {
          pos = 0;
          buffer[0] = '\0';
          ui_input[0] = '\0';
          ui_draw();
        }
      } else if (event.type == SDL_WINDOWEVENT &&
                (event.window.event == SDL_WINDOWEVENT_EXPOSED ||
                event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)) {
        ui_draw();
      }
    } SDL_StopTextInput();
    return NULL;
  }
  
  static void ui_print(const char *format, ...) {
    char buffer[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    if (!buffer[0] || buffer[0] == '\n') return;
    buffer[strcspn(buffer, "\r\n")] = '\0';
    char title[1040];
    snprintf(title, sizeof(title), "%s", buffer);
    SDL_SetWindowTitle(ui_window, title);
  }

  static void ui_close(void) {
    for (int i = 0; i < 15; i++) {
      if (ui_pieces[i])
        SDL_DestroyTexture(ui_pieces[i]);
    } if (ui_font) TTF_CloseFont(ui_font);
    if (ui_renderer) SDL_DestroyRenderer(ui_renderer);
    if (ui_window) SDL_DestroyWindow(ui_window);
    TTF_Quit(); SDL_Quit();
  }
#endif

void printBoard() {
  #ifdef GRAPHICS
    ui_events();
  #else
    printf("\n");
    for (int row = 0; row < 8; row++) {
      for (int col = 0; col < 16; col++) {
        if (col == 0)
        printf(" %d  ", flip ? row + 1:8 - row);
        int file, rank;
        if (flip) {
          file = 8 - 1 - col;
          rank = 8 - 1 - row;
        } else { file = col; rank = row; }
        int sq = rank * 16 + file;
        if (sq & 0x88) continue;
        #ifdef WIN64
          char p[] = ".kpnbrq--KPNBRQ";
          printf("%c ", p[board[sq] & 15]);
        # else
          const char *pieces[] = {
            ".", "\u265a", "\u265f", "\u265e", "\u265d", "\u265c", "\u265b", " ",
            " ", "\u2654", "\u2659", "\u2658", "\u2657", "\u2656", "\u2655"
        }; printf("%s ", pieces[board[sq] & 15]);
        #endif
      } printf("\n");
    } if (flip == 0)
    printf("\n    a b c d e f g h\n\n");
    else printf("\n    h g f e d c b a\n\n");
  #endif
}

int attack(int sq, int col) {
  for (int pceType = 1; pceType < 7; pceType++) {
    int pce = pceType | col; if (pceType == 2) {
      int dir = ((col == 8) ? 16 : -16);
      for (int cap = -1; cap <= 1; cap += 2) {
        int src = sq + dir + cap;
        if (!(src & 0x88) && board[src] == pce) return 1;
      }
    } else { int slider = pceType & 0x04;
      for (int d = 0; d < 8; d++) {
        int dir = offsets[pceType][d];
        if (dir == 0) { break; } int src = sq; do { 
          src += dir; if (src & 0x88) break; int att = board[src];
          if (att != 0) { if (att == pce) { return 1; } break; }
        } while (slider);
      }
    }
  } return 0;
}

void genMoves(MList *mList, int caps) {
  if (mList) { mList->count = 0; } for (int src = 0; src < 120; src++) {
    int pce = board[src]; if ((src & 0x88) || ((pce & side) == 0)) continue;
    int pceType = pce & 7; for (int i = 0; i < 8; i++) {
      int dir = offsets[pceType][i]; if (dir == 0) break;
      if (pce == 10) { dir *= -1; } int dst = src + dir;
      while (1) { if (dst & 0x88) { break; } int capSq = dst;
        if (pceType == 2 && dst == ep) capSq ^= 16;
        int capPce = board[capSq]; if (capPce & side) break;
        if (pceType == 2) {
          if (!((dst - src) & 7) && capPce) break;
          if (((dst - src) & 7) && capPce == 0) break;
        } if (pceType == 2 && ((dst >> 4) == (side == 8 ? 0 : 7))) {
          for (int prom = 6; prom > 2; prom--) {
            if (caps == 0) mList->moves[mList->count++] = (Move) {
              src, dst, capSq, pce, capPce, prom, 0
            }; else if (caps && capPce) mList->moves[mList->count++] = (Move) {
              src, dst, capSq, pce, capPce, prom, 0
            };}} else if (caps == 0) mList->moves[mList->count++] = (Move)
          { src, dst, capSq, pce, capPce, 0, 0 };
        else if (caps && capPce) mList->moves[mList->count++] = (Move)
          { src, dst, capSq, pce, capPce, 0, 0 };
        if (pceType == 2) {
          if ((src >> 4) != ((side == 8) ? 6 : 1)) break;
          if ((dst >> 4) != ((side == 8) ? 5 : 2)) break;
        } else if (pceType == 1) {
          if ((dir != 1) && (dir != -1)) break;
          if (dir == 1) {
            if (side == 8 && (castle & 1) == 0) break;
            if (side == 16 && !(castle & 4)) break;
            if (board[src + 1] || board[src + 2]) break;
            if (attack(src, 24 - side) || attack(src + 1, 24 - side)) break;
          } if (dir == -1) {
            if (side == 8 && !(castle & 2)) break;
            if (side == 16 && !(castle & 8)) break;
            if (board[src - 1] || board[src - 2] || board[src - 3]) break;
            if (attack(src, 24 - side) || attack(src - 1, 24 - side)) break;
          } if (src != ((side == 8) ? 116: 4)) break;
          if (abs(src-dst) > 1) break;
        } if (capPce & (24 - side)) break;
        if ((pceType & 4) == 0 && pceType != 2 && pceType != 1) break;
        dst += dir;
      }
    }
  }
}

int inCheck(int color) {
  return attack(kingSq[color >> 4], 24 - color);
}

void setHash() {
  hash = 0; for (int sq = 0; sq < 120; sq++) {
    if (sq & 0x88) { continue; } int pce = board[sq], col = -1;
    if (pce == 0) { continue; } col = pce & 8 ? 0 : 1;
    if (col >= 0) hash ^= hashPiece[col][pce & 7][sq];
  } if (side == 16) hash ^= hashSide;
}

void undo() {
  gamePly--;
  Move move = game[gamePly].move;
  side = game[gamePly].side;
  ep = game[gamePly].ep;
  castle = game[gamePly].castle;
  fifty = game[gamePly].fifty;
  hash = game[gamePly].hash;
  board[move.dst] = 0;
  board[move.src] = move.pce;
  board[move.capSq] = move.capPce;
  if ((move.pce & 7) == 1) kingSq[side >> 4] = move.src;
  if ((move.pce & 7) == 1 &&
     ((move.src == 116) || (move.src == 4))) {
    switch(move.dst) {
      case 118: board[119] = 13; board[117] = 0; break;
      case 114: board[112] = 13; board[115] = 0; break;
      case 6: board[7] = 21; board[5] = 0; break;
      case 2: board[0] = 21; board[3] = 0; break;
    }
  }
}

int make(Move move) {
  game[gamePly].move = move;
  game[gamePly].side = side;
  game[gamePly].ep = ep;
  game[gamePly].castle = castle;
  game[gamePly].fifty = fifty;
  game[gamePly].hash = hash;
  gamePly++;
  board[move.capSq] = 0;
  board[move.src] = 0;
  board[move.dst] = move.pce;
  if ((move.pce & 7) == 1) kingSq[side >> 4] = move.dst;
  ep = -1; if ((move.pce & 7) == 2) {
    int srcRank = move.src >> 4;
    int dstRank = move.dst >> 4;
    if (
      (srcRank == ((side == 8) ? 6 : 1)) &&
      (dstRank == ((side == 8) ? 4 : 3))
    ) ep = move.dst ^ 16;
    if ((move.dst >> 4) == (side == 8 ? 0 : 7))
      board[move.dst] = move.prom | side;
  } if ((move.pce & 7) == 1 && ((move.src == 116) || (move.src == 4))) {
    switch(move.dst) {
      case 118: board[117] = 13; board[119] = 0; break;
      case 114: board[115] = 13; board[112] = 0; break;
      case 6: board[5] = 21; board[7] = 0; break;
      case 2: board[3] = 21; board[0] = 0; break;
    }
  } castle &= board[move.src + 8];
  castle &= board[move.dst + 8];
  if (move.capPce || (move.pce & 7) == 2) fifty = 0;
  else { fifty++; } side = 24 - side;
  if (inCheck(24 - side)) { undo(); return 0; }
  setHash(); return 1;
}

int getTimeMs() {
  #ifdef WIN64
    return GetTickCount ();
  #else
    struct timeval t;
    gettimeofday (&t, NULL);
    return t.tv_sec*1000 + t.tv_usec / 1000;
  #endif
}

void perft(int d) {
  if (d == 0) { nodes++; return; }
  MList mList; genMoves(&mList, 0);
  for (int i = 0; i < mList.count; i++) {
    Move move = mList.moves[i];
    if (make(move) == 0) continue;
    perft(d - 1);
    undo();
  }
}

int eval() {
  int score = 0;
  for (int sq = 0; sq < 120; sq++) {
    if (sq & 0x88) continue;
    int pce = board[sq];
    if (pce) {
      int pceType = pce & 7;
      int value = material[pceType] + (pceType < 6 ? pst[sq] : 0);
      score += (pce & 8) ? value : -value;
      if (pce == 9 && (sq == 114 || sq == 118)) score += 30;
      if (pce == 17 && (sq == 2 || sq == 6)) score -= 30;
    }
  } return (side == 8) ? score : -score;
}

void sortMoves(MList *mList, int ply) {
  for (int mv = 0; mv < mList->count; mv++) {
    Move *move = &mList->moves[mv];
    int pvSrc = pvTable[0][ply].src;
    int pvDst = pvTable[0][ply].dst;
    if (move->src == pvSrc && move->dst == pvDst) 
    { move->score = 20000; } else if (move->capPce) {
      int att = board[move->src] & 7;
      int vic = move->capPce & 7;
      move->score = vic * 100 - att + 10000;
    } else {
      if (move->src == killMoves[0][ply].src &&
          move->dst == killMoves[0][ply].dst)
        move->score = 9000;
      else if (killMoves[1][ply].src == move->src
           && killMoves[1][ply].dst == move->dst)
        move->score = 8000;
      else move->score = histScores[board[move->src] & 15][move->dst];
    }
  } int count = mList->count;
  for (int mv1 = 0; mv1 < count - 1; mv1++) {
    for (int mv2 = mv1 + 1; mv2 < count; mv2++) {
      if (mList->moves[mv1].score <
          mList->moves[mv2].score) {
        Move temp = mList->moves[mv1];
        mList->moves[mv1] = mList->moves[mv2];
        mList->moves[mv2] = temp;
      }
    }
  }
}

int quiesce(int ply, int alpha, int beta) {
  if (stop) { return 0; } nodes++;
  if ((nodes & 1023) == 0 && (getTimeMs() - tick) >= st) stop = 1;
  pvLength[ply] = ply; if (ply >= 62) return eval();
  if (gamePly >= 1022) { return eval(); } int score = eval();
  if (score >= beta) return beta;
  if (score > alpha) alpha = score;
  MList mList; genMoves(&mList, 1);
  sortMoves(&mList, ply);
  for (int i = 0; i < mList.count; i++) {
    Move move = mList.moves[i];
    if (make(move) == 0) continue;
    int score = -quiesce(ply + 1, -beta, -alpha);
    undo(); if (stop) return 0;
    if (score > alpha) {
      if (score >= beta) return beta;
      alpha = score; pvTable[ply][ply] = move;
      for (int n = ply + 1; n < pvLength[ply + 1]; n++)
        pvTable[ply][n] = pvTable[ply + 1][n];
      pvLength[ply] = pvLength[ply + 1];
    }
  } return alpha;
}

int reps() {
  int reps = 0;
  for (int i = gamePly - fifty; i < gamePly; i++)
    if (game[i].hash == hash) reps++;
  return reps;
}

int search(int depth,int ply,int alpha,int beta){
  if (stop) { return 0; } int legalMoves = 0, score = 0;
  if (depth == 0) { return quiesce(ply, alpha, beta); } nodes++;
  if ((nodes & 1023) == 0) if ((getTimeMs() - tick) >= st) stop = 1;
  pvLength[ply] = ply; 
  if (ply && reps()) return 0;
  if (ply >= 62) return eval();
  if (gamePly >= 1022) return eval();
  int check = inCheck(side);
  if (check) depth++;
  MList mList; genMoves(&mList, 0);
  sortMoves(&mList, ply);
  for (int i = 0; i < mList.count; i++) {
    Move move = mList.moves[i];
    if (make(move) == 0) continue;
    legalMoves++;
    score = -search(depth-1,ply+1,-beta,-alpha);
    undo(); if (stop) return 0;
    if (score > alpha) {
      if (move.capPce == 0)
        histScores[board[move.src] & 15] [move.dst] += depth;
      if (score >= beta) {
        if (move.capPce == 0) {
          killMoves[1][ply] = killMoves[0][ply];
          killMoves[0][ply] = move;
        } return beta;
      } alpha = score;
      pvTable[ply][ply] = move;
      for (int n = ply + 1; n < pvLength[ply + 1]; n++)
        pvTable[ply][n] = pvTable[ply + 1][n];
      pvLength[ply] = pvLength[ply + 1];
    }
  } if (legalMoves == 0) {
    if (check) return -49000 + ply;
    else return 0;
  } if (fifty >= 100) return 0;
  return alpha;
}

char *moveStr(Move move) {
  static char mStr[5]; mStr[0] = (move.src & 7) + 'a',
  mStr[1] = 8 - ((move.src >> 4) & 7) + '0', mStr[2] = (move.dst & 7) + 'a',
  mStr[3] = 8 - ((move.dst >> 4) & 7) + '0', mStr[4] = "\0--nbrq"[move.prom];
  return mStr;
}

char *gameStr() {
  static char gStr[2048]; int len = 0;
  gStr[0] = '\0'; for (int i = 0; i < gamePly; i++) {
    len += sprintf(gStr + len, "%s ", moveStr(game[i].move));
  } return gStr;
}

Move parseMove(char *moveStr) {
  Move illegal = { 0 };
  int srcFile = moveStr[0] - 'a';
  int srcRank = 8 - (moveStr[1] - '0');
  int dstFile = moveStr[2] - 'a';
  int dstRank = 8 - (moveStr[3] - '0');
  int src = srcRank * 16 + srcFile;
  int dst = dstRank * 16 + dstFile;
  int prom = moveStr[4] & 0x5f;
  if (prom) {
    switch (prom) {
      case 'Q': prom = 6; break; case 'R': prom = 5; break;
      case 'B': prom = 4; break; case 'N': prom = 3; break;
      default: prom = 6;
    }
  } MList mList; genMoves(&mList, 0);
  for (int i = 0; i < mList.count; i++) {
    Move move = mList.moves[i];
    if (src == move.src && dst == move.dst &&
      (move.prom ? (prom == move.prom) : 1)) {
      if (make(move)) { undo(); return move; }
    }
  } return illegal;
}

void printResult() {
  MList mList; genMoves(&mList, 0);
  int legalMoves = 0;
  for (int i = 0; i < mList.count; i++) {
    if (make(mList.moves[i]) == 0) continue;
    legalMoves++; undo();
  } if (legalMoves == 0) {
    if (inCheck(side)) {
      if (side == 8) {
        printf("0-1 { Black mates }\n");
      } else printf("1-0 { White mates }\n");
    } else printf("1/2-1/2 { Stalemate }\n");
  } else if (reps() == 2) printf("1/2-1/2 { Draw by repetition }\n");
  else if (fifty >= 100) printf("1/2-1/2 { Draw by fifty move rule }\n");
}

void openBook() {
  bookFile = fopen("book.txt", "r");
  if (bookFile == 0) printf("Opening book missing\n");
}

int bookMove() {
  MList bookMoves;
  bookMoves.count = 0;
  char bookLine[2048];
  char *gameLine = gameStr();
  if (bookFile != NULL) {
    fseek(bookFile, 0, SEEK_SET);
    while (fgets(bookLine, 2048, bookFile)) {
      int match = 1;
      for (int i = 0; i<strlen(gameLine); i++) {
        if (bookLine[i] == '\0' ||
            bookLine[i] != gameLine[i]) {
          match = 0; break;
        }
      } if (match && bookMoves.count < 512) {
        char *next = &bookLine[strlen(gameLine)];
        Move move = parseMove(next);
        bookMoves.moves[bookMoves.count] = move;
        bookMoves.count++;
      }
    }
  } if (bookMoves.count == 0) return 0;
  srand(time(NULL)); int rIndex = rand() % bookMoves.count;
  Move bestMove = bookMoves.moves[rIndex];
  make(bestMove);
  
  #ifdef GRAPHICS
    ui_last_from = bestMove.src;
    ui_last_to = bestMove.dst;
    ui_draw();
  #endif
  
  if (cli) printf("Book ");
  printf("move %s", moveStr(bestMove)); printf("\n");
  if (cli) { printResult(); printBoard(); }
  fflush(stdout); return 1;
}

void closeBook() {
  if (bookFile) fclose(bookFile);
  bookFile = NULL;
}

void think() {
  if (bookMove()) return;
  tick = getTimeMs(); stop = 0; nodes = 0;
  memset(pvTable,0,sizeof(pvTable));
  memset(pvLength,0,sizeof(pvLength));
  memset(killMoves,0,sizeof(killMoves));
  memset(histScores,0,sizeof(histScores));
  Move bestMove = { 0 }; for (int d = 1; d <= sd; d++) {
    int s = search(d, 0, -50000, 50000);
    if (stop) { break; } bestMove = pvTable[0][0];
    if (post) { printf("%d %d %d %d ", d, s, (getTimeMs()-tick) / 10, nodes);
    for (int i = 0; i < pvLength[0]; i++) {
      Move move = pvTable[0][i];
      printf("%s", moveStr(move));
      if (i < pvLength[0] - 1) printf(" ");
    } printf("\n"); fflush(stdout);
    } if (abs(s) > 48000) break;
  } if (bestMove.pce == 0) return; make(bestMove);
  
  #ifdef GRAPHICS
    ui_last_from = bestMove.src;
    ui_last_to = bestMove.dst;
    ui_draw();
  #endif
  
  printf("move ");
  printf("%s", moveStr(bestMove)); printf("\n"); fflush(stdout);
  if (cli) { printResult(); printBoard(); }
}

int main(int argc, char *argv[]) {
  #ifdef GRAPHICS
    ui_init();
  #endif
  printf("MacroChess by CMK, type \"help\" if stuck\n");
  openBook(); signal(SIGINT, SIG_IGN); char command[512] = "new\n"; do {
    #ifndef GRAPHICS
      if (!strcmp(command, "xboard\n")) { cli = 0; post = 1; continue; }
      if (!strncmp(command, "protover", 8)) {
        printf("feature myname=\"MacroChess\" done=1\n");
        fflush(stdout); continue;
      }
    #endif
    if (!strcmp(command, "new\n")) {
      #ifdef GRAPHICS
        printf("MacroChess by CMK, type \"help\" if stuck\n");
        ui_selected_square = -1;
        ui_last_from = -1;
        ui_last_to = -1;
      #endif
      srand(0); for (int col = 0; col < 2; col++) for (int t = 0; t < 7; t++)
      for (int sq = 0; sq < 120; sq++) hashPiece[col][t][sq] = rand();
      hashSide = rand(); side = 8; ep = -1; castle = 15; fifty = 0;
      kingSq[0] = 116; kingSq[1] = 4; for (int sq = 0; sq < 128; sq++) {
      board[sq] = 15; } int white[8] = { 13, 11, 12, 14, 9, 12, 11, 13 };
      int i = 8; while (i--) {
        board[i+112] = white[i]; board[i+96] = 10; board[i+32] = 0;
        board[i+48] = 0; board[i+64] = 0; board[i+80] = 0;
        board[i+16] = 18; board[i] = board[i + 112] + 8;
      } board[8] = 7; board[12] = 3; board[15] = 11;
      board[120] = 13; board[124] = 12; board[127] = 14;
      for (int row = 0; row < 8; row++) for (int col = 0; col < 8; col++)
      pst[16*row+col] = 28.25-((col-3.5)*(col-3.5))-((row-3.5)*(row-3.5));
      gamePly = 0; force = 0; setHash();
      if (cli) { printBoard(); } continue;
    } if (!strncmp(command, "time", 4)) {
      st = (atoi(command + 5) * 10) / 30; sd = 63; continue;
    } if (!strncmp(command, "st", 2)) {
      st = atoi(command + 3) * 1000; sd = 63; continue;
    } if (!strncmp(command, "sd", 2)) {
      sd = atoi(command + 3); st = 1e6; continue;
    } if (!strcmp(command, "white\n")) { force = 0; side = 8; continue; }
    if (!strcmp(command, "black\n")) { force = 0; side = 16; continue; }
    if (!strcmp(command, "force\n")) { force = 1; continue; }
    #ifndef GRAPHICS
      if (!strcmp(command, "post\n")) { post = 1; continue; }
    #endif
    if (!strcmp(command, "nopost\n")) { post = 0; continue; }
    if (!strcmp(command, "go\n")) { think(); continue; }
    if (command[0] >= 'a' && command[0] <= 'z' &&
    command[1] >= '0' && command[1] <= '9') {
      Move move = parseMove(command);
      if (move.pce == 0) { printf("Illegal move: %s\n", command); continue; }
      else { setHash(); make(move); }
      if (cli) { printResult(); printBoard(); }
      if (force == 0) { think(); continue; }
    } if (!strcmp(command, "undo\n")) {
      if (gamePly > 0) { 
        undo();
        #ifdef GRAPHICS
          printf("MacroChess by CMK, type \"help\" if stuck\n");
        #endif
      } if (cli) { printBoard(); } continue;
    } if (!strncmp(command, "perft", 5)) {
      tick = getTimeMs(); nodes = 0;
      int d = atoi(command + 6); if (cli == 0) printBoard();
      printf("Perft depth %d ", d); perft(d); int time = getTimeMs() - tick;
      printf("nodes %d time %d\n", nodes, time); continue;
    } if (!strcmp(command, "help\n")) {
      #ifdef GRAPHICS
        printf("Commands: {e2e4}, new, force, go, undo, flip, st {time}, sd {depth}, quit");
      #else
        printf("\ncli\tCLI mode\nxboard\tXboard mode\nnew\tstart new game\n");
        printf("white\twhite to play\nblack\tblack to play\nforce\tedit mode\n");
        printf("st 5\tfixed time\nsd 8\tfixed depth\npost\tprint PV lines\n");
        printf("nopost\tthink quietly\ngo\tengine move\ne2e4\tuser move\n");
        printf("undo\tundo move\nperft 5\trun test\nboard\tprint board\n");
        printf("flip\tflip board\nhelp\tthis reference\nquit\texit program\n\n");
      #endif
    } if (!strcmp(command, "board\n")) { printBoard(); continue; }
    if (!strcmp(command, "flip\n")) {
      flip ^= 1; if (cli) printBoard(); continue;
    } if (!strcmp(command, "cli\n")) { cli = 1; post = 0; printBoard(); continue; }
    if (!strcmp(command, "quit\n")) break;
  }
  
  #ifdef GRAPHICS
    while (ui_getline(command, sizeof(command))); ui_close();
  #else
    while (fgets(command, sizeof(command), stdin));
  #endif
  
  closeBook(); return 0;
}