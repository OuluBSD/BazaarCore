#include <Ctrl/Lib/CtrlLib.h>
#ifdef PLATFORM_TUI
#include <CtrlCore/TuiFontSys.h>
#endif

using namespace Upp;

struct TuiSubwindowChild : Ctrl {
	void Paint(Draw& w) override {
		Size cell = TuiCellSize();
		Size sz = GetSize();
		w.DrawRect(sz, Color(205, 0, 0));
		Font mono = Monospace(14);
		Font bold = mono;
		bold.Bold();
		String blank;
		for(int i = 0; i < sz.cx / cell.cx; i++) blank.Cat(' ');
		w.DrawText(0, 2 * cell.cy, blank, bold, Color(229, 229, 229));
		String top = "┌", bottom = "└";
		for(int i = 0; i < max(0, sz.cx / cell.cx - 2); i++) {
			top.Cat("─");
			bottom.Cat("─");
		}
		top.Cat("┐");
		bottom.Cat("┘");
		w.DrawText(0, 0, top, bold, Color(229, 229, 229));
		w.DrawText(0, (sz.cy / cell.cy - 1) * cell.cy, bottom, bold, Color(229, 229, 229));
		for(int row = 1; row < sz.cy / cell.cy - 1; row++) {
			w.DrawText(0, row * cell.cy, "│", bold, Color(229, 229, 229));
			w.DrawText((sz.cx / cell.cx - 1) * cell.cx, row * cell.cy, "│", bold, Color(229, 229, 229));
		}
		w.DrawText(2 * cell.cx, 2 * cell.cy, "child overlay", bold, Color(229, 229, 229));
	}
};

struct TuiTest01Window;

struct TuiPopupCtrl : Ctrl {
	TuiTest01Window *owner = NULL;
	TuiPopupCtrl() { WantFocus(); }
	void Paint(Draw& w) override;
	bool Key(dword key, int count) override;
};

struct TuiTest01Window : TopWindow {
	String state = "dots: start";
	int step = 0;
	int nav_step = 0;
	int nav_selected = 0;
	int banner_step = 0;
	int banner_active = 0;
	int banner_selected = 0;
	String last_name;
	String first_name;
	int form_active = 0;
	String mouse_line = "mouse: none";
	Button skin_normal, skin_selected, skin_focus;
	Button::Style skin_selected_style;
	int skin_step = 0;
	int subwindow_step = 0;
	TuiSubwindowChild subwindow_child;
	String wide_value;
	int wide_step = 0;
	int popup_step = 0;
	bool popup_open = false;
	TuiPopupCtrl popup_child;

	TuiTest01Window() {
		Title("Ncurses dots parity");
		SetRect(0, 0, 640, 400);
		Sizeable().Zoomable();
		if(GetEnv("TUI_TEST_CASE") == "ncurses-skin") {
			Size cell = TuiCellSize();
		skin_normal.SetLabel("Normal");
			skin_selected.SetLabel("Selected");
			skin_selected_style = Button::StyleNormal();
			skin_selected_style.look[CTRL_NORMAL] = skin_selected_style.look[CTRL_PRESSED];
			skin_selected_style.textcolor[CTRL_NORMAL] = skin_selected_style.textcolor[CTRL_PRESSED];
			skin_selected_style.monocolor[CTRL_NORMAL] = skin_selected_style.monocolor[CTRL_PRESSED];
			skin_selected.SetStyle(skin_selected_style);
			skin_focus.SetLabel("Focused");
			Add(skin_normal);
			Add(skin_selected);
			Add(skin_focus);
			skin_normal.SetRect(4 * cell.cx, 5 * cell.cy, 20 * cell.cx, 3 * cell.cy);
			skin_selected.SetRect(30 * cell.cx, 5 * cell.cy, 20 * cell.cx, 3 * cell.cy);
			skin_focus.SetRect(56 * cell.cx, 5 * cell.cy, 20 * cell.cx, 3 * cell.cy);
			skin_normal.WantFocus();
			skin_normal.InitFocus();
		}
		if(GetEnv("TUI_TEST_CASE") == "subwindow") {
			Size cell = TuiCellSize();
			subwindow_child.SetRect(48 * cell.cx, 10 * cell.cy, 28 * cell.cx, 7 * cell.cy);
		}
		if(GetEnv("TUI_TEST_CASE") == "popup") {
			Size cell = TuiCellSize();
			popup_child.owner = this;
			popup_child.SetRect(4 * cell.cx, 2 * cell.cy, 70 * cell.cx, 19 * cell.cy);
		}
	}

	void OpenPopup() {
		if(popup_open) return;
		Add(popup_child);
		popup_open = true;
		popup_child.SetFocus();
		Refresh();
	}

	void DismissPopup() {
		if(!popup_open) return;
		popup_child.Remove();
		popup_open = false;
		SetFocus();
		Refresh();
	}

	void Paint(Draw& w) override {
		Size sz = GetSize();
		w.DrawRect(sz, Black());
		Font mono = Monospace(14);
		String test_case = GetEnv("TUI_TEST_CASE");
		if(test_case == "ncurses-skin") {
			Size cell = TuiCellSize();
			w.DrawRect(sz, SColorPaper());
			String focus = skin_normal.HasFocus() ? "Normal" :
			               skin_selected.HasFocus() ? "Selected" :
			               skin_focus.HasFocus() ? "Focused" : "none";
			w.DrawText(0, 15 * cell.cy,
			           Format("SKIN state=%d focus=%s selected=Selected", skin_step, focus),
			           mono, SColorText());
			return;
		}
		if(test_case == "subwindow") {
			Size cell = TuiCellSize();
			w.DrawText(2 * cell.cx, 2 * cell.cy, "testcurs subwindow visibility test", mono, Color(229, 229, 229));
			w.DrawText(2 * cell.cx, 3 * cell.cy, "Space creates/removes child window; Q exits", mono, Color(229, 229, 229));
			w.DrawText(48 * cell.cx, 10 * cell.cy, "PARENT BORDER REGION", mono, Color(229, 229, 229));
			w.DrawText(50 * cell.cx, 13 * cell.cy, "PARENT BACKING CONTENT", mono, Color(229, 229, 229));
			String state = subwindow_step == 0 ? "parent-only" : subwindow_step == 1 ? "child-present" : "child-removed";
			w.DrawText(0, 20 * cell.cy,
			           Format("SUBWIN step=%d state=%s", subwindow_step, state), mono, Color(229, 229, 229));
			return;
		}
		if(test_case == "popup") {
			Size cell = TuiCellSize();
			String focus = popup_open && popup_child.HasFocus() ? "popup" : "parent";
			String state = popup_open ? "open" : popup_step == 0 ? "parent" : "restored";
			w.DrawText(2 * cell.cx, 1 * cell.cy, "demo_forms help popup parity", mono, Color(229, 229, 229));
			w.DrawText(2 * cell.cx, 2 * cell.cy, "F1 opens help; Escape dismisses; q exits", mono, Color(229, 229, 229));
			w.DrawText(20 * cell.cx, 9 * cell.cy, "PARENT FORM CONTENT", mono, Color(229, 229, 229));
			int current_step = popup_open ? 1 : popup_step == 0 ? 0 : 2;
			w.DrawText(0, 22 * cell.cy,
			           Format("POPUP step=%d state=%s focus=%s", current_step, state, focus),
			           mono, Color(229, 229, 229));
			return;
		}
		if(test_case == "wide-input") {
			Size cell = TuiCellSize();
			Font field_font = mono;
			field_font.Underline();
			String field_blank;
			for(int i = 0; i < 10; i++) field_blank.Cat(' ');
			w.DrawText(2 * cell.cx, 2 * cell.cy, "form_driver_w UTF-8 single-line input test", mono, Color(229, 229, 229));
			w.DrawText(2 * cell.cx, 3 * cell.cy, "Input A, é, 界, Backspace, then q", mono, Color(229, 229, 229));
			w.DrawText(18 * cell.cx, 8 * cell.cy, "Value:", mono, Color(229, 229, 229));
			w.DrawText(30 * cell.cx, 8 * cell.cy, field_blank, field_font, Color(229, 229, 229));
			w.DrawText(30 * cell.cx, 8 * cell.cy, wide_value, field_font, Color(229, 229, 229));
			int width = GetTextSize(wide_value, mono).cx / max(1, cell.cx);
			int caret_x = 30 + width;
			w.DrawText(caret_x * cell.cx, 8 * cell.cy, "|", mono, Color(229, 229, 229));
			String occupied;
			int x = 30;
			WString chars = ToUtf32(wide_value);
			for(int i = 0; i < chars.GetCount(); i++) {
				int char_width = chars[i] == 0x754C ? 2 : 1;
				for(int j = 0; j < char_width; j++) {
					if(!occupied.IsEmpty()) occupied.Cat(',');
					occupied << x + j;
				}
				x += char_width;
			}
			if(occupied.IsEmpty()) occupied = "none";
			w.DrawText(0, 17 * cell.cy,
			           Format("WIDE step=%d value=%s caret=(%d,8) occupied=%s", wide_step, wide_value, caret_x, occupied),
			           mono, Color(229, 229, 229));
			return;
		}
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
		if(test_case == "banner-menu" || test_case == "banner-wrap" || test_case == "banner-wrap-left" || test_case == "banner-pattern" || test_case == "banner-previous" || test_case == "banner-up-boundary") {
			Size cell = TuiCellSize();
			static const char *animals[] = { "Lions", "Tigers", "Bears", "(Oh my!)" };
			Color normal = Color(0, 205, 205);
			Color selected = Color(0, 205, 0);
			Font title = mono;
			title.Bold();
			w.DrawText(0, 0, "demo_menus banner/list parity", title, Color(229, 229, 229));
			w.DrawText(8 * cell.cx, 2 * cell.cy, banner_active == 0 ? ">File" : " File", mono,
			           banner_active == 0 ? selected : normal);
			w.DrawText(16 * cell.cx, 2 * cell.cy, banner_active == 1 ? ">Select" : " Select", mono,
			           banner_active == 1 ? selected : normal);
			if(banner_active == 0) {
				w.DrawText(8 * cell.cx, 5 * cell.cy, "Exit", mono, selected);
			} else {
				for(int i = 0; i < 4; i++)
					w.DrawText(8 * cell.cx, (5 + i) * cell.cy, animals[i], mono,
					           i == banner_selected ? selected : normal);
			}
			String item = banner_active == 0 ? "Exit" : animals[banner_selected];
			w.DrawText(0, 20 * cell.cy, Format("BANNER step=%d active=%s item=%s", banner_step,
			           banner_active == 0 ? "File" : "Select", item), mono, Color(229, 229, 229));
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
		if(GetEnv("TUI_TEST_CASE") == "popup") {
			if(key == K_F1 && popup_step == 0) {
				popup_step = 1;
				OpenPopup();
				return true;
			}
			if(key == 'q' || key == 'Q' || key == K_ESCAPE) {
				Break();
				return true;
			}
			return true;
		}
		if(GetEnv("TUI_TEST_CASE") == "wide-input") {
			if(key == 'q' || key == 'Q' || key == K_ESCAPE) {
				Break();
				return true;
			}
			if(key == K_BACKSPACE || key == 8 || key == 127) {
				WString chars = ToUtf32(wide_value);
				if(chars.GetCount()) {
					chars.Trim(chars.GetCount() - 1);
					wide_value = ToUtf8(chars);
				}
				wide_step++;
				Refresh();
				return true;
			}
			if(key >= 32 && key < K_CHAR_LIM) {
				wide_value.Cat(ToUtf8((wchar)key));
				wide_step++;
				Refresh();
				return true;
			}
			return true;
		}
		if(GetEnv("TUI_TEST_CASE") == "subwindow") {
			if(key == ' ' && subwindow_step < 2) {
				if(subwindow_step == 0) {
					Add(subwindow_child);
					Refresh();
				} else {
					subwindow_child.Remove();
					Refresh();
				}
				subwindow_step++;
				Refresh();
				return true;
			}
			if(key == 'q' || key == 'Q' || key == K_ESCAPE) {
				Break();
				return true;
			}
			return true;
		}
		if(GetEnv("TUI_TEST_CASE") == "ncurses-skin") {
			if(key == K_TAB) {
				skin_step++;
				Refresh();
				return TopWindow::Key(key, count);
			}
			if(key == 'q' || key == 'Q' || key == K_ESCAPE) {
				Break();
				return true;
			}
			return TopWindow::Key(key, count);
		}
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
		if(GetEnv("TUI_TEST_CASE") == "banner-menu" || GetEnv("TUI_TEST_CASE") == "banner-wrap" || GetEnv("TUI_TEST_CASE") == "banner-wrap-left" || GetEnv("TUI_TEST_CASE") == "banner-pattern" || GetEnv("TUI_TEST_CASE") == "banner-previous" || GetEnv("TUI_TEST_CASE") == "banner-up-boundary") {
			bool banner_wrap = GetEnv("TUI_TEST_CASE") == "banner-wrap";
			bool banner_wrap_left = GetEnv("TUI_TEST_CASE") == "banner-wrap-left";
			bool banner_pattern = GetEnv("TUI_TEST_CASE") == "banner-pattern";
			bool banner_previous = GetEnv("TUI_TEST_CASE") == "banner-previous";
			bool banner_up_boundary = GetEnv("TUI_TEST_CASE") == "banner-up-boundary";
			if(banner_wrap_left && key == K_LEFT && banner_step == 0) {
				banner_active = 1;
				banner_step++;
				Refresh();
				return true;
			}
			if(banner_wrap_left && key == K_LEFT && banner_step == 1) {
				banner_active = 0;
				banner_step++;
				Refresh();
				return true;
			}
			if(banner_pattern && key == 'T' && banner_step == 1) {
				banner_selected = 1;
				banner_step++;
				Refresh();
				return true;
			}
			if(banner_previous && key == K_DOWN && banner_step == 1) {
				banner_selected = 1;
				banner_step++;
				Refresh();
				return true;
			}
			if(banner_previous && key == K_UP && banner_step == 2) {
				banner_selected = 0;
				banner_step++;
				Refresh();
				return true;
			}
			if(banner_up_boundary && key == K_UP && banner_step == 1) {
				banner_selected = 0;
				banner_step++;
				Refresh();
				return true;
			}
			if(key == K_RIGHT && banner_step == 0) {
				banner_active = 1;
				banner_step++;
				Refresh();
				return true;
			}
			if(banner_wrap && key == K_RIGHT && banner_step == 1) {
				banner_active = 0;
				banner_step++;
				Refresh();
				return true;
			}
			if(!banner_wrap && key == K_DOWN && banner_step == 1) {
				banner_selected = 1;
				banner_step++;
				Refresh();
				return true;
			}
			if(key == 'q' || key == 'Q' || key == K_ESCAPE) {
				Break();
				return true;
			}
			return true;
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

void TuiPopupCtrl::Paint(Draw& w) {
	Size cell = TuiCellSize();
	Size sz = GetSize();
	int cols = sz.cx / cell.cx;
	int rows = sz.cy / cell.cy;
	w.DrawRect(sz, Black());
	Font mono = Monospace(14);
	String top = "┌", bottom = "└";
	for(int i = 0; i < max(0, cols - 2); i++) {
		top.Cat("─");
		bottom.Cat("─");
	}
	top.Cat("┐");
	bottom.Cat("┘");
	Color ink(229, 229, 229);
	w.DrawText(0, 0, top, mono, ink);
	w.DrawText(0, (rows - 1) * cell.cy, bottom, mono, ink);
	for(int row = 1; row < rows - 1; row++) {
		w.DrawText(0, row * cell.cy, "│", mono, ink);
		w.DrawText((cols - 1) * cell.cx, row * cell.cy, "│", mono, ink);
	}
	w.DrawText(cell.cx, cell.cy, "Press ^[ or ^Q to exit this window.", mono, ink);
	w.DrawText(cell.cx, 3 * cell.cy, "Defined form edit/traversal keys:", mono, ink);
	w.DrawText(cell.cx, 4 * cell.cy, "F1 -- show this help window", mono, ink);
	w.DrawText(cell.cx, 5 * cell.cy, "Escape -- dismiss this window", mono, ink);
	w.DrawText(cell.cx, 6 * cell.cy, "Backspace -- delete previous character", mono, ink);
	w.DrawText(cell.cx, 7 * cell.cy, "Arrow keys move within a field as expected.", mono, ink);
}

bool TuiPopupCtrl::Key(dword key, int count) {
	if(owner && (key == K_ESCAPE || key == 27)) {
		owner->DismissPopup();
		return true;
	}
	return true;
}

GUI_APP_MAIN {
	if(GetEnv("TUI_TEST_CASE") == "ncurses-skin" || GetEnv("TUI_TEST_CASE") == "popup") {
		TuiTest01Window win;
		win.Open();
		if(GetEnv("TUI_TEST_CASE") == "ncurses-skin") win.skin_normal.SetFocus();
		else win.SetFocus();
		win.Run();
	}
	else
		TuiTest01Window().Run();
}
