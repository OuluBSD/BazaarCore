#include <locale.h>
#include <menu.h>
#include <ncurses.h>
#include <stdlib.h>
#include <string.h>

static const char *selected_name(int step) {
	return step == 2 ? "Open" : step == 3 ? "Save" : "none";
}

static void draw_case(MENU *menu, WINDOW *menu_win, int step, int posted) {
	erase();
	attrset(COLOR_PAIR(1));
	if(step >= 1 && step <= 3)
		attrset(COLOR_PAIR(3) | A_BOLD);
	mvaddstr(0, 1, "File");
	attrset(COLOR_PAIR(1));
	mvaddstr(0, 7, "Edit");
	mvaddstr(9, 2, "MenuBar File/Edit comparison");
	mvaddstr(10, 2, "F10 focuses File; Down opens; Down selects Save; Escape dismisses");
		const char *state = step == 0 ? "closed" : step == 1 ? "menubar-focused" :
		                    step < 4 ? "open" : "dismissed";
		mvprintw(23, 0, "MENUBAR step=%d state=%s selected=%s", step, state, selected_name(step));
	wnoutrefresh(stdscr);
	if(posted)
		wrefresh(menu_win);
	doupdate();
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
	init_pair(2, COLOR_BLACK, COLOR_WHITE);
	init_pair(3, COLOR_WHITE, COLOR_BLUE);

	ITEM *items[] = {
		new_item("Open", NULL),
		new_item("Save", NULL),
		new_item("Exit", NULL),
		NULL
	};
	MENU *menu = new_menu(items);
	WINDOW *menu_win = newwin(3, 18, 1, 0);
	WINDOW *menu_sub = derwin(menu_win, 3, 16, 0, 1);
	if(!menu || !menu_win || !menu_sub) {
		endwin();
		return 3;
	}
	set_menu_win(menu, menu_win);
	set_menu_sub(menu, menu_sub);
	set_menu_format(menu, 3, 1);
	set_menu_mark(menu, "");
	set_menu_fore(menu, COLOR_PAIR(2) | A_BOLD);
	set_menu_back(menu, COLOR_PAIR(1));
	set_menu_grey(menu, COLOR_PAIR(1));
	set_menu_spacing(menu, 1, 0, 0);
	if(post_menu(menu) != E_OK) {
		endwin();
		return 4;
	}
	unpost_menu(menu);

	int step = 0;
	int posted = 0;
	for(;;) {
		draw_case(menu, menu_win, step, posted);
		int key = getch();
		if(key == KEY_F(10) && step == 0) {
			step = 1;
			continue;
		}
		if(key == KEY_DOWN && step == 1) {
			step = 2;
			posted = 1;
			werase(menu_win);
			post_menu(menu);
			continue;
		}
		if(key == KEY_DOWN && posted && step == 2) {
			menu_driver(menu, REQ_DOWN_ITEM);
			step = 3;
			continue;
		}
		if(key == 27 && posted) {
			unpost_menu(menu);
			posted = 0;
			step = 4;
			continue;
		}
		if(key == 'q' || key == 'Q')
			break;
	}
	if(posted) unpost_menu(menu);
	free_menu(menu);
	for(int i = 0; items[i]; i++) free_item(items[i]);
	delwin(menu_sub);
	delwin(menu_win);
	endwin();
	return 0;
}
