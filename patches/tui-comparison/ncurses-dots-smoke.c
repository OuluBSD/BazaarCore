#include <locale.h>
#include <ncurses.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <ctype.h>

static int clip_printw_line(WINDOW *win, int y, int x, const char *fmt, ...) {
    WINDOW *sub = derwin(win, 1, getmaxx(win) - x, y, x);
    if (!sub) return ERR;
    scrollok(sub, FALSE);
    wattron(sub, COLOR_PAIR(4));
    va_list ap;
    va_start(ap, fmt);
    int rc = vw_printw(sub, fmt, ap);
    va_end(ap);
    delwin(sub);
    return rc;
}

static void write_clip_report(int step, int rc) {
    const char *path = getenv("CLIP_REPORT");
    if (!path || !*path) return;
    FILE *f = fopen(path, step == 0 ? "w" : "a");
    if (!f) return;
    fprintf(f, "step=%d rc=%s viewport=(20,8,20,8) origin=(35,11) text=ABCDEFGHIJKL visible=5 clipped=7\n",
            step, rc == ERR ? "ERR" : "OK");
    fclose(f);
}

static const char *nav_items[] = {
    "General Test", "Pad Test", "Scroll Test", "Input Test", "Output Test"
};

static void draw_nav_menu(int selected, int step) {
    attrset(A_NORMAL);
    mvaddstr(3, 20, "PDCurses Test Program");
    for (int i = 0; i < (int)(sizeof(nav_items) / sizeof(nav_items[0])); i++)
        mvaddstr(5 + i, 25, nav_items[i]);
    attrset(A_REVERSE);
    mvaddstr(5 + selected, 25, nav_items[selected]);
    attrset(A_NORMAL);
    mvaddstr(13, 3, "Use Up and Down Arrows to select - Enter to run - Q to quit");
    mvprintw(15, 0, "NAV step=%d selected=%s", step, nav_items[selected]);
}

static void draw_form_case(const char *last_name, const char *first_name, int active) {
    char state[200];
    int caret_x = active == 0 ? 2 + (int)strlen(last_name) : 22 + (int)strlen(first_name);
    erase();
    attron(COLOR_PAIR(3));
    mvaddstr(1, 17, "Sample Form Page 1");
    mvaddstr(3, 2, "Last Name");
    mvaddstr(3, 22, "First Name");
    mvaddstr(3, 36, "Middle Name");
    mvaddstr(6, 2, "Comments");
    mvaddstr(4, 2, last_name);
    mvaddstr(4, 22, first_name);
    mvaddch(4, caret_x, '|');
    mvaddstr(4, 36, "");
    mvaddstr(4, 57, "Forms Entry Test");
    snprintf(state, sizeof(state), "FORM active=%s caret=(%d,4) Last Name=%s First Name=%s",
             active == 0 ? "Last Name" : "First Name", caret_x, last_name, first_name);
    mvaddstr(15, 0, state);
    attroff(COLOR_PAIR(3));
}

int main(void) {
    int form_case = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "form-input");
    setlocale(LC_ALL, "");
    initscr();
    if (form_case) raw(); else cbreak();
    noecho();
    if (form_case) curs_set(0);
    keypad(stdscr, TRUE);
    mousemask(ALL_MOUSE_EVENTS | REPORT_MOUSE_POSITION, NULL);
    if (has_colors()) {
        start_color();
        init_pair(1, COLOR_CYAN, COLOR_BLACK);
        init_pair(2, COLOR_GREEN, COLOR_BLACK);
        init_pair(3, COLOR_WHITE, COLOR_BLACK);
        if (NCURSES_EXT_FUNCS && COLORS > 15) {
            if (init_extended_pair(4, 15, COLOR_BLACK) == ERR) {
                endwin();
                return 2;
            }
        } else {
            endwin();
            return 2;
        }
    }
    int step = 0;
    int ch;
    int corners = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "corners");
    int linebox = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "linebox");
    int scroll_case = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "scroll");
    int clip_case = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "clip");
    int resize_case = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "resize");
    int menu_nav = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "menu-nav");
    int resize_seen = 0;
    int alternate = corners || linebox || scroll_case || clip_case || resize_case || menu_nav;
    WINDOW *scroll_win = NULL;
    WINDOW *clip_win = NULL;
    if (scroll_case) {
        scroll_win = newwin(8, 40, 8, 20);
        if (!scroll_win) { endwin(); return 3; }
        scrollok(scroll_win, TRUE);
        wattron(scroll_win, COLOR_PAIR(4));
        for (int row = 0; row < 8; row++)
            mvwprintw(scroll_win, row, 0, "row %02d: scroll sample", row);
    }
    if (clip_case) {
        clip_win = newwin(8, 20, 8, 20);
        if (!clip_win) { endwin(); return 4; }
        werase(clip_win);
        wattron(clip_win, COLOR_PAIR(4));
        write_clip_report(0, clip_printw_line(clip_win, 3, 15, "%s", "ABCDEFGHIJKL"));
    }
    char mouse_line[80] = "mouse: none";
    int nav_selected = 0;
    int nav_step = 0;
    char last_name[32] = "";
    char first_name[32] = "";
    int form_active = 0;
    while (1) {
        if (form_case) {
            draw_form_case(last_name, first_name, form_active);
            refresh();
            ch = getch();
            if (ch == 17) break; /* Ctrl-Q validates and exits in demo_forms. */
            if (ch == 14) { form_active = 1; continue; } /* REQ_NEXT_FIELD */
            if (ch == 16) { form_active = 0; continue; } /* REQ_PREV_FIELD */
            if (isprint((unsigned char)ch)) {
                char *value = form_active ? first_name : last_name;
                size_t used = strlen(value);
                if (used + 1 < 32) { value[used] = (char)ch; value[used + 1] = '\0'; }
            }
            continue;
        }
        if (menu_nav) {
            erase();
            draw_nav_menu(nav_selected, nav_step);
            refresh();
            ch = getch();
            if (ch == KEY_DOWN) {
                if (nav_selected < (int)(sizeof(nav_items) / sizeof(nav_items[0])) - 1)
                    nav_selected++;
                nav_step++;
                continue;
            }
            if (ch == KEY_UP) {
                if (nav_selected > 0)
                    nav_selected--;
                nav_step++;
                continue;
            }
            if (ch == 'q' || ch == 'Q' || ch == 27) break;
            continue;
        }
        erase();
        attron(COLOR_PAIR(3) | A_BOLD);
        mvaddstr(alternate ? 2 : 0, 0,
                 corners ? "drawing corners smoke test" :
                 linebox ? "line and box clear-redraw test" :
                 scroll_case ? "scroll one row smoke test" :
                 clip_case ? "clip printw viewport test" :
                 resize_case ? "terminal resize smoke test" : "dots parity smoke test");
        attroff(A_BOLD | COLOR_PAIR(3));
        attron(COLOR_PAIR(4));
        mvprintw(alternate ? 3 : 1, 0, "Step: %d   Space advances   Q exits", step);
        attroff(COLOR_PAIR(4));
        if (corners) {
            attron(COLOR_PAIR(1));
            mvaddch(0, 0, 'A');
            mvaddch(0, COLS - 1, 'B');
            mvaddch(LINES - 1, 0, 'C');
            mvaddch(LINES - 1, COLS - 1, 'D');
            attroff(COLOR_PAIR(1));
        } else if (linebox) {
            attron(COLOR_PAIR(1));
            if (step == 0) {
                mvhline(12, 30, ACS_HLINE, 20);
                mvvline(7, 40, ACS_VLINE, 10);
            } else {
                mvaddch(6, 10, ACS_ULCORNER);
                mvhline(6, 11, ACS_HLINE, 58);
                mvaddch(6, 69, ACS_URCORNER);
                mvvline(7, 10, ACS_VLINE, 11);
                mvvline(7, 69, ACS_VLINE, 11);
                mvaddch(18, 10, ACS_LLCORNER);
                mvhline(18, 11, ACS_HLINE, 58);
                mvaddch(18, 69, ACS_LRCORNER);
                attron(COLOR_PAIR(3));
                mvaddstr(9, 20, "box after clear");
                attroff(COLOR_PAIR(3));
            }
            attroff(COLOR_PAIR(1));
        } else if (resize_case) {
            if (resize_seen && COLS == 90 && LINES == 30) {
                attron(COLOR_PAIR(4));
                mvaddstr(26, 0, "resize: 90x30");
                attroff(COLOR_PAIR(4));
            }
        } else if (scroll_case || clip_case) {
            /* Persistent viewport is refreshed after stdscr's header. */
        } else {
            if (has_colors()) attron(COLOR_PAIR(1));
            mvaddch(4 + step, 2 + step, '*');
            if (has_colors()) attroff(COLOR_PAIR(1));
            if (has_colors()) attron(COLOR_PAIR(2));
            mvaddstr(6, 0, step ? "dots: moved" : "dots: start");
            mvaddstr(8, 0, mouse_line);
            if (has_colors()) attroff(COLOR_PAIR(2));
        }
        refresh();
        if (scroll_case) wrefresh(scroll_win);
        if (clip_case) wrefresh(clip_win);
        ch = getch();
        if (resize_case && ch == KEY_RESIZE) {
            resize_seen = 1;
            continue;
        }
        if (ch == 'q' || ch == 'Q' || ch == 27) break;
        if (ch == ' ') {
            if (scroll_case) {
                scroll(scroll_win);
                mvwprintw(scroll_win, 7, 0, "row %02d: scroll sample", step + 8);
            }
            if (clip_case) {
                werase(clip_win);
                write_clip_report(step + 1, clip_printw_line(clip_win, 3, 15, "%s", "ABCDEFGHIJKL"));
            }
            step++;
        }
        if (ch == KEY_MOUSE) {
            MEVENT event;
            if (getmouse(&event) == OK) {
                const char *event_name = NULL;
                if (event.bstate & BUTTON1_PRESSED)
                    event_name = "BUTTON1_PRESSED";
                else if (event.bstate & BUTTON1_CLICKED)
                    event_name = "BUTTON1_CLICKED";
                if (event_name) {
                    snprintf(mouse_line, sizeof(mouse_line), "mouse: %s x=%d y=%d", event_name, event.x, event.y);
                    const char *path = getenv("MOUSE_REPORT");
                    FILE *report = path ? fopen(path, "w") : NULL;
                    if (report) { fprintf(report, "event=%s x=%d y=%d\n", event_name, event.x, event.y); fclose(report); }
                }
            }
        }
    }
    if (scroll_win) delwin(scroll_win);
    if (clip_win) delwin(clip_win);
    endwin();
    return 0;
}
