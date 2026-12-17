#include <locale.h>
#include <ncurses.h>

static const char *state_name(int step)
{
	return step == 0 ? "normal" : step == 1 ? "focused" :
	       step == 2 ? "activated" : "disabled";
}

static const char *selected_name(int step)
{
	return step == 0 || step == 3 ? "Other" : "Action";
}

static void draw_button(int y, const char *label, int selected, int disabled)
{
	if(disabled)
		attrset(COLOR_PAIR(3));
	else if(selected)
		attrset(COLOR_PAIR(2) | A_BOLD);
	else
		attrset(COLOR_PAIR(1));
	mvaddnstr(y, 2, "            ", 12);
	mvaddstr(y, 5, label);
	mvaddnstr(y + 1, 2, "            ", 12);
}

static void draw_case(int step)
{
	erase();
	draw_button(4, "Other", step == 0 || step == 3, 0);
	draw_button(7, "Action", step == 1 || step == 2, step == 3);
	attrset(COLOR_PAIR(1));
	mvprintw(22, 0, "BUTTON s=%d target=Action state=%s sel=%s run=%d dis=%d",
	         step, state_name(step), selected_name(step), step >= 2, step == 3);
	wnoutrefresh(stdscr);
	doupdate();
}

int main(void)
{
	setlocale(LC_ALL, "");
	if(!initscr()) return 2;
	cbreak();
	noecho();
	keypad(stdscr, TRUE);
	curs_set(0);
	start_color();
	use_default_colors();
	init_pair(1, COLOR_WHITE, COLOR_BLACK);
	init_pair(2, COLOR_BLACK, COLOR_WHITE);
	init_pair(3, 8, COLOR_BLACK); /* xterm-256color palette slot 8 */

	int step = 0;
	for(;;) {
		draw_case(step);
		int key = getch();
		if(key == '\t' && step == 0) {
			step = 1;
			continue;
		}
		if((key == '\n' || key == KEY_ENTER) && step == 1) {
			step = 2;
			continue;
		}
		if(key == 'd' && step == 2) {
			step = 3;
			continue;
		}
		if(key == 'q' || key == 'Q')
			break;
	}
	endwin();
	return 0;
}
