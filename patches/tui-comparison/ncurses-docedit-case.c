#include <locale.h>
#include <ncurses.h>
#include <stdio.h>
#include <string.h>

#define WIDTH 52
#define HEIGHT 10
#define LEFT 3
#define TOP 2
#define MAX_TEXT 1024
#define MAX_VISUAL 64

typedef struct { int start, length; } VisualLine;
static char text[MAX_TEXT] =
    "alpha beta\n"
    "gamma delta epsilon zeta eta theta iota kappa lambda mu nu xi omicron\n"
    "third line\nfourth line\nfifth line\nsixth line\nseventh line\neighth line\n"
    "ninth line\ntenth line\neleventh line\ntwelfth line";
static int cursor_pos;
static int step;
static int scroll_top;
static VisualLine visual[MAX_VISUAL];
static int visual_count;

static void build_visual_lines(void)
{
    visual_count = 0;
    int line_start = 0;
    int length = (int)strlen(text);
    while(line_start <= length && visual_count < MAX_VISUAL) {
        int end = line_start;
        while(end < length && text[end] != '\n') end++;
        int part = line_start;
        if(part == end) {
            visual[visual_count++] = (VisualLine){part, 0};
        }
        while(part < end && visual_count < MAX_VISUAL) {
            int n = end - part;
            if(n > WIDTH) n = WIDTH;
            visual[visual_count++] = (VisualLine){part, n};
            part += n;
        }
        if(end == length) break;
        line_start = end + 1;
    }
}

static void cursor_visual(int *row, int *col)
{
    for(int i = 0; i < visual_count; i++) {
        int end = visual[i].start + visual[i].length;
        if(cursor_pos < end || (cursor_pos == end && i == visual_count - 1)) {
            *row = i;
            *col = cursor_pos - visual[i].start;
            return;
        }
        if(cursor_pos == end && i + 1 < visual_count && visual[i + 1].start == cursor_pos) {
            *row = i + 1;
            *col = 0;
            return;
        }
    }
    *row = visual_count ? visual_count - 1 : 0;
    *col = visual_count ? visual[*row].length : 0;
}

static void logical_position(int *line, int *column)
{
    *line = *column = 0;
    for(int i = 0; i < cursor_pos && text[i]; i++) {
        if(text[i] == '\n') { (*line)++; *column = 0; }
        else (*column)++;
    }
}

static void draw_case(void)
{
    build_visual_lines();
    int row, col, line, column;
    cursor_visual(&row, &col);
    logical_position(&line, &column);
    if(row < scroll_top) scroll_top = row;
    if(row >= scroll_top + HEIGHT) scroll_top = row - HEIGHT + 1;
    erase();
    for(int vy = 0; vy < HEIGHT; vy++) {
        int i = scroll_top + vy;
        if(i >= visual_count) break;
        for(int x = 0; x < visual[i].length && x < WIDTH; x++)
            mvaddch(TOP + vy, LEFT + x, text[visual[i].start + x]);
    }
    if(row >= scroll_top && row < scroll_top + HEIGHT) {
        int y = TOP + row - scroll_top;
        int x = LEFT + col;
        chtype c = ' ';
        if(col < visual[row].length) c = (unsigned char)text[visual[row].start + col];
        attron(A_REVERSE);
        mvaddch(y, x, c);
        attroff(A_REVERSE);
    }
    mvprintw(22, 0, "DOC s=%d pos=%d logical=%d,%d cell=%d,%d scroll=%d",
             step, cursor_pos, column, line, LEFT + col, TOP + row - scroll_top, scroll_top);
    refresh();
}

static void move_down(int rows)
{
    int row, col;
    cursor_visual(&row, &col);
    int target = row + rows;
    if(target >= visual_count) target = visual_count - 1;
    if(target < 0) target = 0;
    cursor_pos = visual[target].start + (col < visual[target].length ? col : visual[target].length);
}

int main(void)
{
    setlocale(LC_ALL, "");
    if(!initscr()) return 2;
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    for(;;) {
        draw_case();
        int key = getch();
        int length = (int)strlen(text);
        if(key == KEY_RIGHT && cursor_pos < length) cursor_pos++;
        else if(key == '!' && length + 1 < MAX_TEXT) {
            memmove(text + cursor_pos + 1, text + cursor_pos, (size_t)(length - cursor_pos + 1));
            text[cursor_pos++] = '!';
            if(step == 1) step = 2;
        }
        else if(key == KEY_DOWN) {
            move_down(1);
            if(step == 2) step = 3;
        }
        else if(key == KEY_NPAGE) {
            move_down(8);
            if(step == 3) step = 4;
        }
        else if(key == 'q' || key == 'Q') break;
        if(step == 0 && cursor_pos == 6) step = 1;
    }
    endwin();
    return 0;
}
