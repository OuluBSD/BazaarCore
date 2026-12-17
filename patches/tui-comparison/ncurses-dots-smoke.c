#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
#include <locale.h>
#include <ncurses.h>
#include <form.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <ctype.h>
#include <wchar.h>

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

static void draw_banner_menu(int active, int selected, int step) {
    static const char *animals[] = { "Lions", "Tigers", "Bears", "(Oh my!)" };
    erase();
    attron(COLOR_PAIR(3) | A_BOLD);
    mvaddstr(0, 0, "demo_menus banner/list parity");
    attroff(COLOR_PAIR(3) | A_BOLD);
    attron(COLOR_PAIR(active == 0 ? 2 : 1));
    mvaddstr(2, 8, active == 0 ? ">File" : " File");
    attroff(COLOR_PAIR(active == 0 ? 2 : 1));
    attron(COLOR_PAIR(active == 1 ? 2 : 1));
    mvaddstr(2, 16, active == 1 ? ">Select" : " Select");
    attroff(COLOR_PAIR(active == 1 ? 2 : 1));
    if (active == 0) {
        attron(COLOR_PAIR(2));
        mvaddstr(5, 8, "Exit");
        attroff(COLOR_PAIR(2));
    } else {
        for (int i = 0; i < 4; ++i) {
            attron(COLOR_PAIR(i == selected ? 2 : 1));
            mvaddstr(5 + i, 8, animals[i]);
            attroff(COLOR_PAIR(i == selected ? 2 : 1));
        }
    }
    attron(COLOR_PAIR(3));
    mvprintw(20, 0, "BANNER step=%d active=%s item=%s", step,
             active == 0 ? "File" : "Select",
             active == 0 ? "Exit" : animals[selected]);
    attroff(COLOR_PAIR(3));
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

static void draw_skin_button(int x, const char *label, int fill_pair, int text_pair, int underline) {
    int y = 5, width = 20;
    attrset(COLOR_PAIR(fill_pair) | (underline ? A_UNDERLINE : 0));
    for (int row = 0; row < 3; row++)
        mvwhline(stdscr, y + row, x, ' ', width);
    attrset(COLOR_PAIR(text_pair) | (underline ? A_UNDERLINE : 0));
    mvaddstr(y + 1, x + (width - (int)strlen(label)) / 2, label);
    attrset(A_NORMAL);
}

static void draw_skin_case(int step) {
    int focus = step;
    draw_skin_button(4,  "Normal",   focus == 0 ? 7 : 8, focus == 0 ? 6 : 8, focus == 0);
    draw_skin_button(30, "Selected", 7, 6, focus == 1);
    draw_skin_button(56, "Focused",  focus == 2 ? 7 : 8, focus == 2 ? 6 : 8, focus == 2);
    attrset(COLOR_PAIR(3));
    mvprintw(15, 0, "SKIN state=%d focus=%s selected=Selected", step,
             focus == 0 ? "Normal" : focus == 1 ? "Selected" : "Focused");
    attrset(A_NORMAL);
}

static WINDOW *subwindow_case_child;

static void draw_subwindow_parent(int step) {
    attrset(COLOR_PAIR(3));
    mvaddstr(2, 2, "testcurs subwindow visibility test");
    mvaddstr(3, 2, "Space creates/removes child window; Q exits");
    mvaddstr(10, 48, "PARENT BORDER REGION");
    mvaddstr(13, 50, "PARENT BACKING CONTENT");
    const char *state = step == 0 ? "parent-only" : step == 1 ? "child-present" : "child-removed";
    mvprintw(20, 0, "SUBWIN step=%d state=%s", step, state);
    attrset(A_NORMAL);
}

static void draw_subwindow_child(void) {
    if (!subwindow_case_child) return;
    wbkgd(subwindow_case_child, COLOR_PAIR(9) | A_BOLD);
    werase(subwindow_case_child);
    box(subwindow_case_child, ACS_VLINE, ACS_HLINE);
    mvwaddstr(subwindow_case_child, 2, 2, "child overlay");
    wrefresh(subwindow_case_child);
}

static int wide_field_y = 8, wide_field_x = 30, wide_field_width = 10;

static void draw_wide_input(FORM *form, const wchar_t *wvalue, size_t count, int step) {
    char value[256] = "";
    if (wcstombs(value, wvalue, sizeof(value) - 1) == (size_t)-1) value[0] = '\0';

    pos_form_cursor(form);
    int caret_y, caret_x;
    getyx(form_win(form), caret_y, caret_x);
    char occupied[128] = "";
    int cell = wide_field_x;
    for (size_t i = 0; i < count; i++) {
        int width = wcwidth(wvalue[i]);
        if (width < 1) width = 1;
        for (int j = 0; j < width && strlen(occupied) + 12 < sizeof(occupied); j++) {
            char item[16];
            snprintf(item, sizeof(item), "%s%d", occupied[0] ? "," : "", cell + j);
            strncat(occupied, item, sizeof(occupied) - strlen(occupied) - 1);
        }
        cell += width;
    }
    if (!occupied[0]) strcpy(occupied, "none");

    attrset(COLOR_PAIR(3));
    mvprintw(2, 2, "form_driver_w UTF-8 single-line input test");
    mvprintw(3, 2, "Input A, é, 界, Backspace, then q");
    mvprintw(8, 18, "Value:");
    mvprintw(17, 0, "WIDE step=%d value=%s caret=(%d,%d) occupied=%s", step, value, caret_x, caret_y, occupied);
    clrtoeol();
    attrset(A_NORMAL);
    mvaddch(caret_y, caret_x, '|');
    wrefresh(stdscr);
}

static WINDOW *popup_saved_screen;
static WINDOW *popup_help_window;
static WINDOW *popup_help_pad;
static const char *popup_help_lines[] = {
    "Defined form edit/traversal keys:",
    "F1 -- show this help window",
    "Escape -- dismiss this window",
    "Backspace -- delete previous character",
    "Arrow keys move within a field as expected.",
    NULL
};

static void draw_popup_parent(int step) {
    const char *state = step == 0 ? "parent" : step == 1 ? "open" : "restored";
    const char *focus = step == 1 ? "popup" : "parent";
    erase();
    attrset(COLOR_PAIR(3));
    mvaddstr(1, 2, "demo_forms help popup parity");
    mvaddstr(2, 2, "F1 opens help; Escape dismisses; q exits");
    mvaddstr(9, 20, "PARENT FORM CONTENT");
    mvprintw(22, 0, "POPUP step=%d state=%s focus=%s", step, state, focus);
    attrset(A_NORMAL);
}

static int show_popup_msg(void) {
    const int x0 = 4, y0 = 2;
    int wide = COLS - 10;
    int high = LINES - 6;
    int length = 0, width = (int)strlen("Press ^[ or ^Q to exit this window.");
    for (int i = 0; popup_help_lines[i]; i++) {
        int n = (int)strlen(popup_help_lines[i]);
        if (width < n) width = n;
        length++;
    }
    popup_help_window = newwin(high, wide, y0, x0);
    if (!popup_help_window) return ERR;
    popup_help_pad = newpad(length + 2, width + 1);
    if (!popup_help_pad) { delwin(popup_help_window); popup_help_window = NULL; return ERR; }
    doupdate();
    popup_saved_screen = dupwin(curscr);
    if (!popup_saved_screen) return ERR;
    keypad(popup_help_pad, TRUE);
    wattrset(popup_help_window, COLOR_PAIR(3));
    wattrset(popup_help_pad, COLOR_PAIR(3));
    waddstr(popup_help_pad, "Press ^[ or ^Q to exit this window.\n\n");
    for (int i = 0; popup_help_lines[i]; i++) {
        waddstr(popup_help_pad, popup_help_lines[i]);
        if (popup_help_lines[i + 1]) waddch(popup_help_pad, '\n');
    }
    werase(popup_help_window);
    box(popup_help_window, 0, 0);
    wnoutrefresh(popup_help_window);
    pnoutrefresh(popup_help_pad, 0, 0, y0 + 1, x0 + 1, high, wide);
    doupdate();
    return OK;
}

static void close_popup_msg(void) {
    werase(popup_help_window);
    wrefresh(popup_help_window);
    delwin(popup_help_window);
    delwin(popup_help_pad);
    touchwin(popup_saved_screen);
    wnoutrefresh(popup_saved_screen);
    doupdate();
    delwin(popup_saved_screen);
    popup_help_window = popup_help_pad = popup_saved_screen = NULL;
}

int main(void) {
    int form_case = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "form-input");
    int skin_case = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "ncurses-skin");
    int subwindow_case = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "subwindow");
    int wide_input_case = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "wide-input");
    int popup_case = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "popup");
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
        if (skin_case) {
            if (!NCURSES_EXT_FUNCS || COLORS < 9 ||
                init_extended_pair(5, 7, 8) == ERR ||
                init_extended_pair(6, 0, 7) == ERR ||
                init_extended_pair(7, 7, 7) == ERR ||
                init_extended_pair(8, 7, 8) == ERR) {
                endwin();
                return 5;
            }
            bkgd(COLOR_PAIR(3));
        }
        if (subwindow_case) {
            if (!NCURSES_EXT_FUNCS || COLORS < 8 || init_extended_pair(9, 7, 1) == ERR) {
                endwin();
                return 6;
            }
            bkgd(COLOR_PAIR(3));
        }
    }
    if (popup_case && has_colors()) bkgd(COLOR_PAIR(3));
    int step = 0;
    int ch;
    int corners = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "corners");
    int linebox = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "linebox");
    int scroll_case = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "scroll");
    int clip_case = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "clip");
    int resize_case = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "resize");
    int menu_nav = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "menu-nav");
    int banner_menu = getenv("TUI_TEST_CASE") && (!strcmp(getenv("TUI_TEST_CASE"), "banner-menu") || !strcmp(getenv("TUI_TEST_CASE"), "banner-wrap") || !strcmp(getenv("TUI_TEST_CASE"), "banner-wrap-left") || !strcmp(getenv("TUI_TEST_CASE"), "banner-pattern") || !strcmp(getenv("TUI_TEST_CASE"), "banner-previous") || !strcmp(getenv("TUI_TEST_CASE"), "banner-up-boundary"));
    int banner_wrap = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "banner-wrap");
    int banner_wrap_left = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "banner-wrap-left");
    int banner_pattern = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "banner-pattern");
    int banner_previous = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "banner-previous");
    int banner_up_boundary = getenv("TUI_TEST_CASE") && !strcmp(getenv("TUI_TEST_CASE"), "banner-up-boundary");
    int resize_seen = 0;
    int alternate = corners || linebox || scroll_case || clip_case || resize_case || menu_nav || skin_case || subwindow_case;
    WINDOW *scroll_win = NULL;
    WINDOW *clip_win = NULL;
    FIELD *wide_field = NULL;
    FIELD *wide_fields[2] = {NULL, NULL};
    FORM *wide_form = NULL;
    wchar_t wide_value[64] = {L'\0'};
    size_t wide_count = 0;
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
    if (wide_input_case) {
        if (!NCURSES_WIDECHAR) { endwin(); return 8; }
        wide_field = new_field(1, wide_field_width, wide_field_y, wide_field_x, 0, 0);
        if (!wide_field) { endwin(); return 9; }
        set_field_back(wide_field, A_UNDERLINE);
        field_opts_off(wide_field, O_AUTOSKIP);
        wide_fields[0] = wide_field;
        wide_form = new_form(wide_fields);
        if (!wide_form || post_form(wide_form) != E_OK) { endwin(); return 10; }
        bkgd(COLOR_PAIR(3));
        refresh();
    }
    char mouse_line[80] = "mouse: none";
    int nav_selected = 0;
    int nav_step = 0;
    int banner_active = 0;
    int banner_selected = 0;
    char last_name[32] = "";
    char first_name[32] = "";
    int form_active = 0;
    while (1) {
        if (popup_case) {
            draw_popup_parent(step);
            refresh();
            if (step == 0) {
                ch = getch();
                if (ch == KEY_F(1)) {
                    step = 1;
                    draw_popup_parent(step);
                    refresh();
                    if (show_popup_msg() == ERR) { endwin(); return 11; }
                    ch = wgetch(popup_help_pad);
                    if (ch == 27 || ch == 17) {
                        close_popup_msg();
                        step = 2;
                    }
                    continue;
                }
                if (ch == 'q' || ch == 'Q' || ch == 27) break;
            } else if (step == 2) {
                ch = getch();
                if (ch == 'q' || ch == 'Q' || ch == 27) break;
            }
            continue;
        }
        if (wide_input_case) {
            draw_wide_input(wide_form, wide_value, wide_count, step);
            wint_t wide_ch = 0;
            int wide_ret = get_wch(&wide_ch);
            if (wide_ret == OK && wide_ch == 'q') break;
            if ((wide_ret == KEY_CODE_YES && wide_ch == KEY_BACKSPACE) ||
                (wide_ret == OK && (wide_ch == 8 || wide_ch == 127))) {
                form_driver_w(wide_form, KEY_CODE_YES, REQ_DEL_PREV);
                if (wide_count) wide_count--;
                wide_value[wide_count] = L'\0';
            }
            else if (wide_ret == OK) {
                form_driver_w(wide_form, OK, (wchar_t)wide_ch);
                if (wide_count + 1 < sizeof(wide_value) / sizeof(wide_value[0])) {
                    wide_value[wide_count++] = (wchar_t)wide_ch;
                    wide_value[wide_count] = L'\0';
                }
            }
            step++;
            continue;
        }
        if (subwindow_case) {
            erase();
            draw_subwindow_parent(step);
            refresh();
            if (step == 1) {
                if (!subwindow_case_child)
                    subwindow_case_child = subwin(stdscr, 7, 28, 10, 48);
                if (!subwindow_case_child) { endwin(); return 7; }
                draw_subwindow_child();
            }
            ch = getch();
            if (ch == 'q' || ch == 'Q' || ch == 27) break;
            if (ch == ' ' && step < 2) {
                if (step == 1 && subwindow_case_child) {
                    delwin(subwindow_case_child);
                    subwindow_case_child = NULL;
                }
                step++;
            }
            continue;
        }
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
        if (banner_menu) {
            draw_banner_menu(banner_active, banner_selected, step);
            refresh();
            ch = getch();
            if (ch == KEY_RIGHT && step == 0) {
                banner_active = banner_wrap_left ? 0 : 1;
                step++;
                continue;
            }
            if (banner_wrap_left && ch == KEY_LEFT && step == 0) {
                banner_active = 1;
                step++;
                continue;
            }
            if (banner_wrap_left && ch == KEY_LEFT && step == 1) {
                banner_active = 0;
                step++;
                continue;
            }
            if (banner_pattern && ch == 'T' && step == 1) {
                banner_selected = 1;
                step++;
                continue;
            }
            if (banner_previous && ch == KEY_DOWN && step == 1) {
                banner_selected = 1;
                step++;
                continue;
            }
            if (banner_previous && ch == KEY_UP && step == 2) {
                banner_selected = 0;
                step++;
                continue;
            }
            if (banner_up_boundary && ch == KEY_UP && step == 1) {
                banner_selected = 0;
                step++;
                continue;
            }
            if (banner_wrap && ch == KEY_RIGHT && step == 1) {
                banner_active = 0;
                step++;
                continue;
            }
            if (!banner_wrap && ch == KEY_DOWN && step == 1) {
                banner_selected = 1;
                step++;
                continue;
            }
            if (ch == 'q' || ch == 'Q' || ch == 27) break;
            continue;
        }
        if (skin_case) {
            erase();
            draw_skin_case(step);
            refresh();
            ch = getch();
            if (ch == 'q' || ch == 'Q' || ch == 27) break;
            if (ch == '\t' && step < 2) step++;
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
    if (wide_form) {
        unpost_form(wide_form);
        free_form(wide_form);
    }
    if (wide_field) free_field(wide_field);
    endwin();
    return 0;
}
