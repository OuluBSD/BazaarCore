#include <Ctrl/Lib/CtrlLib.h>
#ifdef PLATFORM_TUI
#include <CtrlCore/TuiFontSys.h>
#endif

using namespace Upp;

struct TuiTest02Window : TopWindow {
	TuiTest02Window() {
		Title("Ncurses color and attribute parity");
		SetRect(0, 0, 640, 400);
	}

	void Sample(Draw& w, int row, const char *text, Color fg, Color bg, bool paint_bg, bool bold = false) {
		Size cell = TuiCellSize();
		int x = 2 * cell.cx;
		int y = row * cell.cy;
		Font font = Monospace(14);
		if(bold)
			font.Bold();
		int width = (int)strlen(text) * cell.cx;
		if(paint_bg)
			w.DrawRect(x, y, width, cell.cy, bg);
		w.DrawText(x, y, text, font, fg);
	}

	void Paint(Draw& w) override {
		Size cell = TuiCellSize();
		Font font = Monospace(14);
		Sample(w, 0, "colors and attributes parity test", Color(229, 229, 229), Black(), true);
		Sample(w, 2, "NORMAL fg=slot7 bg=slot0", Color(229, 229, 229), Black(), true);
		Sample(w, 3, "BOLD fg=slot7 bg=slot0", Color(229, 229, 229), Black(), true, true);
		Sample(w, 4, "PAIR fg=slot6 bg=slot4", Color(0, 205, 205), Color(0, 0, 238), true);
		Sample(w, 5, "DEFAULT_FG fg=default bg=slot0", Null, Black(), true);
		Sample(w, 6, "DEFAULT_BG fg=slot7 bg=default", Color(229, 229, 229), Null, false);
		Sample(w, 7, "DEFAULT_BOTH fg=default bg=default", Null, Null, false);
	}

	bool Key(dword key, int count) override {
		if(key == 'q' || key == 'Q' || key == K_ESCAPE) {
			Break();
			return true;
		}
		return TopWindow::Key(key, count);
	}
};

GUI_APP_MAIN {
	TuiTest02Window().Run();
}
