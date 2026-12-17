#include <locale.h>
#include <ncurses.h>
#include <time.h>

static const char *month_names[] = {
	"January", "February", "March", "April", "May", "June",
	"July", "August", "September", "October", "November", "December"
};
static const char *weekday_names[] = { "Mo", "Tu", "We", "Th", "Fr", "Sa", "Su" };

static int year = 2026;
static int month = 6;
static int selected = 15;
static int step;

static void draw_case(void)
{
	struct tm first = {0};
	first.tm_year = year - 1900;
	first.tm_mon = month - 1;
	first.tm_mday = 1;
	mktime(&first);
	int offset = (first.tm_wday + 6) % 7;
	int days = 31;
	if(month == 4 || month == 6 || month == 9 || month == 11) days = 30;
	if(month == 2) {
		int leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
		days = leap ? 29 : 28;
	}
	erase();
	attrset(COLOR_PAIR(1));
	mvprintw(1, 21, "%s %d", month_names[month - 1], year);
	for(int col = 0; col < 7; col++)
		mvprintw(3, 10 + col * 5, "%s", weekday_names[col]);
	for(int day = 1; day <= days; day++) {
		int index = offset + day - 1;
		int row = 4 + index / 7;
		int col = index % 7;
		if(day == selected) attron(A_REVERSE);
		mvprintw(row, 10 + col * 5, "%2d", day);
		if(day == selected) attroff(A_REVERSE);
	}
	mvprintw(22, 0, "CAL s=%d date=%04d-%02d-%02d month=%04d-%02d selected=%d",
	         step, year, month, selected, year, month, selected);
	refresh();
}

int main(void)
{
	setlocale(LC_ALL, "");
	if(!initscr()) return 2;
	cbreak();
	noecho();
	keypad(stdscr, TRUE);
	start_color();
	use_default_colors();
	init_pair(1, COLOR_WHITE, COLOR_BLACK);
	for(;;) {
		draw_case();
		int key = getch();
		if(key == KEY_NPAGE && step == 0) {
			year = 2026; month = 7; selected = 15; step = 1;
		}
		else if(key == KEY_RIGHT && step == 1) {
			selected = 18; step = 2;
		}
		else if(key == 'q' || key == 'Q') break;
	}
	endwin();
	return 0;
}
