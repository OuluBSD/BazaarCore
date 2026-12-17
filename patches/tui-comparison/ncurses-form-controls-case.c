#include <locale.h>
#include <form.h>
#include <ctype.h>
#include <string.h>

static FIELD *name_field;
static FIELD *count_field;
static FIELD *anchor_field;
static FORM *form;
static bool option_value;
static bool option_focus;
static int step;
static char name_value[32];
static char count_value[32];

static void draw_case(void)
{
	int y, x;
	attrset(COLOR_PAIR(1));
	mvaddstr(3, 2, "Name:");
	mvaddstr(6, 2, "Count:");
	if(option_focus) attron(A_REVERSE);
	mvprintw(9, 15, "[%c] Enable", option_value ? 'x' : ' ');
	if(option_focus) attroff(A_REVERSE);
	move(22, 0);
	clrtoeol();
	mvprintw(22, 0, "FORM s=%d focus=%s name=%s count=%s option=%d",
	         step, step == 0 ? "anchor" : step <= 3 ? "Name" : step <= 5 ? "Count" : "Option",
	         name_value[0] ? name_value : "-", count_value[0] ? count_value : "-", option_value);
	if(option_focus)
		move(9, 15);
	else
		pos_form_cursor(form);
	getyx(stdscr, y, x);
	(void)y;
	(void)x;
	refresh();
}

int main(void)
{
	setlocale(LC_ALL, "");
	if(!initscr()) return 2;
	cbreak();
	noecho();
	keypad(stdscr, TRUE);
	curs_set(1);
	start_color();
	use_default_colors();
	init_pair(1, COLOR_WHITE, COLOR_BLACK);

	anchor_field = new_field(1, 1, 1, 1, 0, 0);
	name_field = new_field(1, 16, 3, 15, 0, 0);
	count_field = new_field(1, 12, 6, 15, 0, 0);
	if(!anchor_field || !name_field || !count_field) {
		endwin();
		return 3;
	}
	set_field_back(name_field, A_UNDERLINE);
	set_field_back(count_field, A_UNDERLINE);
	field_opts_off(name_field, O_AUTOSKIP);
	field_opts_off(count_field, O_AUTOSKIP);
	set_field_type(count_field, TYPE_INTEGER, 0, 0, 99999);
	FIELD *fields[] = { anchor_field, name_field, count_field, NULL };
	form = new_form(fields);
	if(!form || post_form(form) != E_OK) {
		if(form) free_form(form);
		free_field(anchor_field);
		free_field(name_field);
		free_field(count_field);
		endwin();
		return 4;
	}
	set_current_field(form, anchor_field);
	step = 0;
	for(;;) {
		draw_case();
		wint_t ch;
		int kind = get_wch(&ch);
		if(kind == ERR) continue;
		if(ch == 'q' || ch == 'Q') break;
		if(ch == '\t') {
			if(step == 0) {
				option_focus = false;
				set_current_field(form, name_field);
				step = 1;
			}
			else if(step == 3) {
				set_current_field(form, count_field);
				step = 4;
			}
			else if(step == 5) {
				option_focus = true;
				set_current_field(form, anchor_field);
				step = 6;
			}
			continue;
		}
		if(option_focus) {
			if(ch == ' ') {
				option_value = !option_value;
				step = option_value ? 7 : 8;
			}
			continue;
		}
		if(kind == KEY_CODE_YES) {
			if(ch == KEY_LEFT && step == 2) {
				form_driver(form, REQ_LEFT_CHAR);
				step = 3;
			}
			else if(ch == KEY_RIGHT) form_driver(form, REQ_RIGHT_CHAR);
			continue;
		}
		if(form_driver_w(form, OK, (wchar_t)ch) == E_OK) {
			if(step == 1 && strlen(name_value) + 1 < sizeof(name_value)) {
				size_t n = strlen(name_value);
				name_value[n] = (char)ch;
				name_value[n + 1] = '\0';
				if(strcmp(name_value, "Ada") == 0) step = 2;
			}
			else if(step == 4 && strlen(count_value) + 1 < sizeof(count_value)) {
				size_t n = strlen(count_value);
				count_value[n] = (char)ch;
				count_value[n + 1] = '\0';
				if(strcmp(count_value, "42") == 0) step = 5;
			}
		}
	}
	unpost_form(form);
	free_form(form);
	free_field(anchor_field);
	free_field(name_field);
	free_field(count_field);
	endwin();
	return 0;
}
