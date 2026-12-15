#include <Ctrl/Lib/CtrlLib.h>
#ifdef PLATFORM_TUI
#include <CtrlCore/TuiFontSys.h>
#endif

using namespace Upp;

struct TuiTest01Window : TopWindow {
	String state = "dots: start";
	int step = 0;
	int nav_step = 0;
	int nav_selected = 0;
	String last_name;
	String first_name;
	int form_active = 0;
	String mouse_line = "mouse: none";

	TuiTest01Window() {
		Title("Ncurses dots parity");
		SetRect(0, 0, 640, 400);
		Sizeable().Zoomable();
	}

	void Paint(Draw& w) override {
		Size sz = GetSize();
		w.DrawRect(sz, Black());
		Font mono = Monospace(14);
		String test_case = GetEnv("TUI_TEST_CASE");
		if(test_case == "form-input") {
			Size cell = TuiCellSize();
			Color normal = Color(229, 229, 229);
			int caret_x = form_active == 0 ? 2 + last_name.GetCount() : 22 + first_name.GetCount();
			w.DrawText(17 * cell.cx, 1 * cell.cy, "Sample Form Page 1", mono, normal);
			w.DrawText(2 * cell.cx, 3 * cell.cy, "Last Name", mono, normal);
			w.DrawText(22 * cell.cx, 3 * cell.cy, "First Name", mono, normal);
			w.DrawText(36 * cell.cx, 3 * cell.cy, "Middle Name", mono, normal);
			w.DrawText(2 * cell.cx, 6 * cell.cy, "Comments", mono, normal);
			w.DrawText(2 * cell.cx, 4 * cell.cy, last_name, mono, normal);
			w.DrawText(22 * cell.cx, 4 * cell.cy, first_name, mono, normal);
			w.DrawText(caret_x * cell.cx, 4 * cell.cy, "|", mono, normal);
			w.DrawText(57 * cell.cx, 4 * cell.cy, "Forms Entry Test", mono, normal);
			String active = form_active == 0 ? "Last Name" : "First Name";
			w.DrawText(0, 15 * cell.cy,
			           Format("FORM active=%s caret=(%d,4) Last Name=%s First Name=%s",
			                  active, caret_x, last_name, first_name), mono, normal);
			return;
		}
		if(test_case == "menu-nav") {
			Size cell = TuiCellSize();
			static const char *items[] = { "General Test", "Pad Test", "Scroll Test", "Input Test", "Output Test" };
			Color normal = Color(229, 229, 229);
			w.DrawText(20 * cell.cx, 3 * cell.cy, "PDCurses Test Program", mono, normal);
			for(int i = 0; i < 5; i++) {
				int y = (5 + i) * cell.cy;
				if(i == nav_selected) {
					int width = (int)String(items[i]).GetCount();
					w.DrawRect(Rect(25 * cell.cx, y, (25 + width) * cell.cx, y + cell.cy), normal);
					w.DrawText(25 * cell.cx, y, items[i], mono, Black());
				} else {
					w.DrawText(25 * cell.cx, y, items[i], mono, normal);
				}
			}
			w.DrawText(3 * cell.cx, 13 * cell.cy, "Use Up and Down Arrows to select - Enter to run - Q to quit", mono, normal);
			w.DrawText(0, 15 * cell.cy, Format("NAV step=%d selected=%s", nav_step, items[nav_selected]), mono, normal);
			return;
		}
		if(test_case == "corners" || test_case == "linebox" || test_case == "scroll" || test_case == "clip" || test_case == "resize") {
			Size cell = TuiCellSize();
			Font title = mono;
			title.Bold();
			String heading = test_case == "corners" ? "drawing corners smoke test" :
			                 test_case == "linebox" ? "line and box clear-redraw test" :
			                 test_case == "scroll" ? "scroll one row smoke test" :
			                 test_case == "clip" ? "clip printw viewport test" :
			                 "terminal resize smoke test";
			w.DrawText(0, 2 * cell.cy, heading, title, Color(229, 229, 229));
			w.DrawText(0, 3 * cell.cy, "Step: " + AsString(step) + "   Space advances   Q exits", mono, White());
			if(test_case == "resize") {
				int cols = sz.cx / cell.cx;
				int rows = sz.cy / cell.cy;
				if(cols == 90 && rows == 30)
					w.DrawText(0, 26 * cell.cy, "resize: 90x30", mono, White());
			} else if(test_case == "corners") {
				w.DrawText(0, 0, "A", mono, Color(0, 205, 205));
				w.DrawText(79 * cell.cx, 0, "B", mono, Color(0, 205, 205));
				w.DrawText(0, 24 * cell.cy, "C", mono, Color(0, 205, 205));
				w.DrawText(79 * cell.cx, 24 * cell.cy, "D", mono, Color(0, 205, 205));
			} else if(test_case == "scroll") {
				for(int row = 0; row < 8; row++) {
					String line = Format("row %02d: scroll sample", row + step);
					w.DrawText(20 * cell.cx, (8 + row) * cell.cy, line, mono, White());
				}
			} else if(test_case == "clip") {
				w.Clip(Rect(20 * cell.cx, 8 * cell.cy, 40 * cell.cx, 16 * cell.cy));
				w.DrawText(35 * cell.cx, 11 * cell.cy, "ABCDEFGHIJKL", mono, White());
				w.End();
			} else if(step == 0) {
				w.DrawLine(30 * cell.cx, 12 * cell.cy, 49 * cell.cx, 12 * cell.cy, 1, Color(0, 205, 205));
				w.DrawLine(40 * cell.cx, 7 * cell.cy, 40 * cell.cx, 16 * cell.cy, 1, Color(0, 205, 205));
			} else {
				w.DrawLine(11 * cell.cx, 6 * cell.cy, 68 * cell.cx, 6 * cell.cy, 1, Color(0, 205, 205));
				w.DrawLine(11 * cell.cx, 18 * cell.cy, 68 * cell.cx, 18 * cell.cy, 1, Color(0, 205, 205));
				w.DrawLine(10 * cell.cx, 7 * cell.cy, 10 * cell.cx, 17 * cell.cy, 1, Color(0, 205, 205));
				w.DrawLine(69 * cell.cx, 7 * cell.cy, 69 * cell.cx, 17 * cell.cy, 1, Color(0, 205, 205));
				w.DrawText(10 * cell.cx, 6 * cell.cy, "┌", mono, Color(0, 205, 205));
				w.DrawText(69 * cell.cx, 6 * cell.cy, "┐", mono, Color(0, 205, 205));
				w.DrawText(10 * cell.cx, 18 * cell.cy, "└", mono, Color(0, 205, 205));
				w.DrawText(69 * cell.cx, 18 * cell.cy, "┘", mono, Color(0, 205, 205));
				w.DrawText(20 * cell.cx, 9 * cell.cy, "box after clear", mono, White());
			}
			return;
		}
		Font title_font = mono;
		title_font.Bold();
		w.DrawText(2, 2, "dots parity smoke test", title_font, Color(229, 229, 229));
		w.DrawText(2, 24, "Step: " + AsString(step) + "   Space advances   Q exits", mono, White());
		int x = 16 + step * 8;
		int y = 64 + step * 16;
		w.DrawText(x, y, "*", mono, Color(0, 205, 205));
		w.DrawText(2, 100, state, mono, Color(0, 205, 0));
		w.DrawText(2, 128, mouse_line, mono, White());
	}

	void LeftDown(Point p, dword) override {
		Size cell = TuiCellSize();
		int x = p.x / max(1, cell.cx);
		int y = p.y / max(1, cell.cy);
		mouse_line = Format("mouse: LeftDown x=%d y=%d", x, y);
		String report = GetEnv("MOUSE_REPORT");
		if(!report.IsEmpty()) SaveFile(report, Format("event=LeftDown x=%d y=%d\n", x, y));
		Refresh();
	}

	bool Key(dword key, int count) override {
		if(GetEnv("TUI_TEST_CASE") == "form-input") {
			if(key == K_CTRL_Q || key == 17) {
				Break();
				return true;
			}
			if(key == K_CTRL_N || key == 14) {
				form_active = 1;
				Refresh();
				return true;
			}
			if(key == K_CTRL_P || key == 16) {
				form_active = 0;
				Refresh();
				return true;
			}
			if(key >= 32 && key < 127) {
				if(form_active == 0) last_name.Cat((char)key);
				else first_name.Cat((char)key);
				Refresh();
				return true;
			}
			return true;
		}
		if(GetEnv("TUI_TEST_CASE") == "menu-nav") {
			if(key == K_DOWN) {
				nav_selected = min(nav_selected + 1, 4);
				nav_step++;
				Refresh();
				return true;
			}
			if(key == K_UP) {
				nav_selected = max(nav_selected - 1, 0);
				nav_step++;
				Refresh();
				return true;
			}
		}
		if(key == 'q' || key == 'Q' || key == K_ESCAPE) {
			Break();
			return true;
		}
		if(key == ' ') {
			step++;
			state = "dots: moved";
			Refresh();
			return true;
		}
		return TopWindow::Key(key, count);
	}
};

GUI_APP_MAIN {
	TuiTest01Window().Run();
}
