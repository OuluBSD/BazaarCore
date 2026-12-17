#include <locale.h>
#include <ncurses.h>

int main(void)
{
 setlocale(LC_ALL, "");
 if(!initscr()) return 2;
 cbreak(); noecho(); keypad(stdscr, TRUE);
 start_color(); use_default_colors(); init_pair(1, COLOR_WHITE, COLOR_BLACK);
 bkgd(COLOR_PAIR(1)); erase();
 const char *names[] = {"NULL", "INSET", "OUTSET", "ASYM"};
 for(int i = 0; i < 4; i++) {
  int x = 2 + (i % 2) * 35, y = 2 + (i / 2) * 9;
  if(i == 1 || i == 2) { WINDOW *win = newwin(7, 28, y, x); box(win, 0, 0); wnoutrefresh(win); }
  int ox = i == 3 ? 2 : (i ? 1 : 0), oy = i ? 1 : 0;
  mvprintw(y + oy, x + ox, "%s", names[i]);
 }
 mvprintw(22, 0, "FRAME s=0"); refresh();
 while(getch() != 'q') {}
 endwin(); return 0;
}
