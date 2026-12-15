#include <locale.h>
#include <ncurses.h>
#include <stdio.h>
#include <stdlib.h>

static void sample(int y, int pair, int bold, const char *text) {
    attrset(COLOR_PAIR(pair) | (bold ? A_BOLD : A_NORMAL));
    mvaddstr(y, 2, text);
}

int main(void) {
    setlocale(LC_ALL, "");
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    if (!has_colors() || start_color() == ERR || use_default_colors() == ERR || COLORS < 16 ||
        init_extended_pair(1, 7, 0) == ERR ||
        init_extended_pair(2, 7, 0) == ERR ||
        init_extended_pair(3, 6, 4) == ERR ||
        init_extended_pair(4, -1, 0) == ERR ||
        init_extended_pair(5, 7, -1) == ERR ||
        init_extended_pair(6, -1, -1) == ERR) {
        endwin();
        fputs("ncurses needs extended color pairs and default colors\n", stderr);
        return 2;
    }

    sample(0, 1, 0, "colors and attributes parity test");
    sample(2, 1, 0, "NORMAL fg=slot7 bg=slot0");
    sample(3, 2, 1, "BOLD fg=slot7 bg=slot0");
    sample(4, 3, 0, "PAIR fg=slot6 bg=slot4");
    sample(5, 4, 0, "DEFAULT_FG fg=default bg=slot0");
    sample(6, 5, 0, "DEFAULT_BG fg=slot7 bg=default");
    sample(7, 6, 0, "DEFAULT_BOTH fg=default bg=default");
    attrset(A_NORMAL);
    refresh();

    int ch;
    while ((ch = getch()) != ERR && ch != 'q' && ch != 'Q' && ch != 27) {}
    endwin();
    return 0;
}
