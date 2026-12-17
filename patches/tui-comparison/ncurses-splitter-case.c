#include <locale.h>
#include <menu.h>
#include <ncurses.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int split_col = 40;
static int step;
static int advanced;
static int dragging;
static const char *drag_state = "idle";
static double split_ratio = 0.5;

static int max_int(int a, int b) { return a > b ? a : b; }

static void report_mouse(const char *event, int x, int y) {
	const char *path = getenv("MOUSE_REPORT");
	FILE *f = path ? fopen(path, "a") : NULL;
	if(f) {
		fprintf(f, "event=%s cell=%d,%d\n", event, x, y);
		fclose(f);
	}
}

static void draw_box(int x, int y, int width, int height) {
	if(width < 3 || height < 3) return;
	mvaddch(y, x, ACS_ULCORNER);
	mvaddch(y, x + width - 1, ACS_URCORNER);
	mvaddch(y + height - 1, x, ACS_LLCORNER);
	mvaddch(y + height - 1, x + width - 1, ACS_LRCORNER);
	mvhline(y, x + 1, ACS_HLINE, width - 2);
	mvhline(y + height - 1, x + 1, ACS_HLINE, width - 2);
	mvvline(y + 1, x, ACS_VLINE, height - 2);
	mvvline(y + 1, x + width - 1, ACS_VLINE, height - 2);
}

static void draw_case(void) {
	int root_h = LINES - 4;
	int right_x = split_col + 1;
	int right_w = COLS - right_x;
	int nested_y = root_h / 2;
	const char *mode = advanced ? "advanced" : "basic";
	erase();
	attrset(COLOR_PAIR(1));
	for(int y = 0; y < root_h; y++) {
		mvaddch(y, split_col - 1, ACS_VLINE);
		mvaddch(y, split_col, ACS_VLINE);
	}
	draw_box(1, 1, split_col - 2, root_h - 2);
	if(advanced) {
		mvhline(nested_y, right_x, ACS_HLINE, right_w);
		draw_box(right_x + 1, 1, right_w - 2, nested_y - 1);
		mvaddstr(2, 3, "L-PLACEHOLDER");
		mvaddstr(2, right_x + 3, "NEST-TOP");
		mvaddstr(nested_y + 2, right_x + 2, "WIDGET: EditString");
		mvaddstr(nested_y + 4, right_x + 2, "Button");
	}
	else {
		draw_box(right_x + 1, 1, right_w - 2, root_h - 2);
		mvaddstr(2, 3, "L-PLACEHOLDER");
		mvaddstr(2, right_x + 2, "R-PLACEHOLDER");
	}
	mvprintw(LINES - 4, 0, "SPLITTER step=%d mode=%s screen=%dx%d drag=%s split=%d",
	         step, mode, COLS, LINES, drag_state, split_col);
	mvprintw(LINES - 3, 0, "ROOT L=0.00,0.00,%d.00,%d.00 R=%d.00,0.00,%d.00,%d.00",
	         split_col - 1, root_h, right_x, right_w, root_h);
	if(advanced)
		mvprintw(LINES - 2, 0, "NEST T=%d.00,0.00,%d.00,%d.00 B=%d.00,%d.00,%d.00,%d.00",
		         right_x, right_w, nested_y, right_x, nested_y + 1, right_w, root_h - nested_y - 1);
	else
		mvaddstr(LINES - 2, 0, "FRAME left=inset right=outset");
	if(advanced)
		mvprintw(LINES - 1, 0, "NEST_TOP_VIEW=%d.00,2.00,%d.00,%d.00",
		         right_x + 2, right_w - 4, nested_y - 3);
	refresh();
}

int main(void) {
	setlocale(LC_ALL, "");
	if(!initscr()) return 2;
	cbreak();
	noecho();
	keypad(stdscr, TRUE);
	curs_set(0);
	start_color();
	use_default_colors();
	init_pair(1, COLOR_WHITE, COLOR_BLACK);
	mousemask(ALL_MOUSE_EVENTS | REPORT_MOUSE_POSITION, NULL);
	/* ncurses' xterm mousemask here enables press reporting only. Request
	   button-drag tracking explicitly so the paired Splitter probe can move. */
	fputs("\033[?1002h", stdout);
	fflush(stdout);
	int key;
	for(;;) {
		draw_case();
		key = getch();
		if(key == 'a' && !advanced) {
			advanced = 1;
			step = 1;
			continue;
		}
		if(key == 'q' || key == 'Q') break;
		if(key == KEY_RESIZE) {
			if(step >= 2 && COLS == 100 && LINES == 30) {
				split_col = (int)(COLS * split_ratio);
				step = 3;
			}
			continue;
		}
		if(key == KEY_MOUSE) {
			MEVENT event;
			if(getmouse(&event) != OK) continue;
			if(event.bstate & BUTTON1_PRESSED) {
				dragging = 1;
				drag_state = "armed";
				report_mouse("BUTTON1_PRESSED", event.x, event.y);
			}
			if(dragging && (event.x != split_col) && (event.bstate & (REPORT_MOUSE_POSITION
#ifdef BUTTON1_MOVED
			                                                | BUTTON1_MOVED
#endif
			                                               ))) {
				split_col = event.x;
				split_ratio = ((double)split_col + 0.5) / max_int(1, COLS);
				drag_state = "moving";
				report_mouse("BUTTON1_MOVED", event.x, event.y);
			}
			if(dragging && (event.bstate & (BUTTON1_RELEASED | BUTTON1_CLICKED))) {
				split_col = event.x;
				split_ratio = ((double)split_col + 0.5) / max_int(1, COLS);
				step = 2;
				dragging = 0;
				drag_state = "finished";
				report_mouse("BUTTON1_RELEASED", event.x, event.y);
			}
			continue;
		}
	}
	fputs("\033[?1002l", stdout);
	fflush(stdout);
	endwin();
	return 0;
}
