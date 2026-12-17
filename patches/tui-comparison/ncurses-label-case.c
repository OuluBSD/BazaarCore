#include <locale.h>
#include <ncurses.h>
#include <ctype.h>
#include <string.h>

static WINDOW *frame;

static void draw_right_label(int y, int left, int width, const char *text, int show_key)
{
	int x = left + width - (int)strlen(text);
	if(show_key) {
		attron(A_UNDERLINE);
		mvaddch(y, x, text[0]);
	attroff(A_UNDERLINE);
		mvaddstr(y, x + 1, text + 1);
	}
	else
		mvaddstr(y, x, text);
}

static void draw_center_label(int y, int left, int width, const char *text)
{
	mvaddstr(y, left + (width - (int)strlen(text)) / 2, text);
}

static void draw_case(int step)
{
	erase();
	attrset(COLOR_PAIR(1));
	draw_right_label(3, 2, 12, "Name:", step != 0);
	mvaddstr(3, 15, "Ada");
	draw_center_label(3, 34, 16, "Centered");
	werase(frame);
	box(frame, 0, 0);
	mvwaddstr(frame, 0, 2, "Details");
	mvwaddstr(frame, 4, 3, "inside");
	attrset(COLOR_PAIR(1));
	mvprintw(22, 0, "LABEL s=%d focus=%s key=%s box=Details",
	         step, step ? "Name" : "anchor", step ? "visible" : "hidden");
	wnoutrefresh(stdscr);
	wnoutrefresh(frame);
	doupdate();
}

int main(void)
{
	setlocale(LC_ALL, "");
	if(!initscr()) return 2;
	cbreak();
	noecho();
	keypad(stdscr, TRUE);
	set_escdelay(50);
	curs_set(0);
	start_color();
	use_default_colors();
	init_pair(1, COLOR_WHITE, COLOR_BLACK);
	frame = newwin(8, 30, 7, 20);
	if(!frame) {
		endwin();
		return 3;
	}

	int step = 0;
	for(;;) {
		draw_case(step);
		int key = getch();
		if(key == 27 && step == 0) {
			int alt_key = getch();
			if(tolower(alt_key) == 'n') step = 1;
			continue;
		}
		if(key == 'q' || key == 'Q')
			break;
	}
	delwin(frame);
	endwin();
	return 0;
}
