#include <CtrlLib/CtrlLib.h>
#include <CtrlCore/TuiFontSys.h>
#include <CtrlCore/TuiDraw.h>
#include <CtrlCore/TuiScreen.h>
#include <CtrlCore/TuiTerminal.h>
#include <CtrlCore/TuiLook.h>

using namespace Upp;

void Check(bool cond, const char *msg)
{
	if(!cond) {
		Cerr() << "FAILED: " << msg << "\n";
		Panic(msg);
	}
	Cout() << "OK   " << msg << "\n";
}

GUI_APP_MAIN
{
	StdLogSetup(LOG_COUT | LOG_FILE);
	TuiInitFontSys();
	TuiInitDraw();
	ChSysInit();

	Size cell = TuiCellSize();
	TuiScreen& screen = TheTuiScreen();
	screen.SetSize(Size(80, 24));

	// 1. Metric inspections
	{
		ArrayCtrl grid;
		Check(grid.GetLineCy() == cell.cy, "ArrayCtrl default linecy is exactly 1 cell (16px)");

		StatusBar status;
		Check(Draw::GetStdFontCy() == cell.cy, "StatusBar default height (GetStdFontCy) is exactly 1 cell (16px)");

		Check(Splitter::StyleDefault().width == cell.cx, "Splitter divider width is exactly 1 cell (8px)");
		Check(TabCtrl::StyleDefault().tabheight == cell.cy, "TabCtrl tabheight is exactly 1 cell (16px)");
		Check(Button::StyleNormal().focusmargin == 0, "Button focusmargin is 0 in TUI");
		Check(Button::StyleNormal().pressoffset == Point(0, 0), "Button pressoffset is (0,0) in TUI");
	}

	// 2. Keyboard interaction on EditField
	{
		EditField edit;
		edit.SetData("Test");
		edit.SetSelection(4, 4); // Caret at end
		edit.Key(K_BACKSPACE, 1);
		Check(edit.GetData() == "Tes", "EditField handles Backspace key");
		edit.Key('t', 1);
		Check(edit.GetData() == "Test", "EditField handles char input");
		edit.Key('!', 1);
		Check(edit.GetData() == "Test!", "EditField appends character");
	}

	// 3. Keyboard interaction on ArrayCtrl
	{
		ArrayCtrl grid;
		grid.AddColumn("Col 1");
		grid.Add("Row 0");
		grid.Add("Row 1");
		grid.Add("Row 2");
		grid.SetCursor(0);
		Check(grid.GetCursor() == 0, "ArrayCtrl initial cursor at 0");
		grid.Key(K_DOWN, 1);
		Check(grid.GetCursor() == 1, "ArrayCtrl K_DOWN moves cursor to row 1");
		grid.Key(K_DOWN, 1);
		Check(grid.GetCursor() == 2, "ArrayCtrl K_DOWN moves cursor to row 2");
		grid.Key(K_UP, 1);
		Check(grid.GetCursor() == 1, "ArrayCtrl K_UP moves cursor back to row 1");
	}

	// 4. Keyboard & mouse interaction on Button
	{
		TopWindow win;
		win.SetRect(0, 0, 200, 100);
		Button btn;
		btn.SetLabel("ClickMe");
		win.Add(btn.SizePos());
		win.Open();
		btn.SetFocus();

		int clicks = 0;
		btn << [&] { clicks++; };

		// Space key activates focused button via TuiDispatchKey
		Ctrl::TuiDispatchKey(K_SPACE, 1);
		Check(clicks == 1, "Button responds to K_SPACE");

		// Mouse left click activates button
		btn.LeftDown(Point(10, 5), 0);
		btn.LeftUp(Point(10, 5), 0);
		Check(clicks == 2, "Button responds to LeftDown + LeftUp click");
	}

	// 5. DropList navigation
	{
		DropList drop;
		drop.Add(10, "First");
		drop.Add(20, "Second");
		drop.Add(30, "Third");
		drop.SetData(10);
		Check((int)drop.GetData() == 10, "DropList initial value is 10");
		drop.Key(K_DOWN, 1);
		Check((int)drop.GetData() == 20, "DropList K_DOWN advances to 20");
		drop.Key(K_DOWN, 1);
		Check((int)drop.GetData() == 30, "DropList K_DOWN advances to 30");
		drop.Key(K_UP, 1);
		Check((int)drop.GetData() == 20, "DropList K_UP retreats to 20");
	}

	// 6. Integrated Dialog Rendering and Error Pattern Audit
	{
		TopWindow win;
		win.SetRect(0, 0, 80 * cell.cx, 24 * cell.cy);

		MenuBar menu;
		StatusBar status;
		Splitter split;
		ArrayCtrl grid;
		ParentCtrl pane;
		EditField edit;
		Button btn;
		DropList drop;

		win.AddFrame(menu);
		win.AddFrame(status);
		menu.Set([=](Bar& b) {
			b.Sub("File", [=](Bar& sub) {
				sub.Add("Test Item", [] {});
			});
		});
		status.Set("Ready");

		grid.AddColumn("Item", 10);
		grid.AddColumn("Qty", 5);
		grid.Add("Apples", "5");
		grid.Add("Oranges", "12");

		edit.SetData("Sample Text");
		btn.SetLabel("Submit");
		drop.Add(1, "Alpha");
		drop.SetData(1);

		pane.Add(edit.LeftPos(8, 120).TopPos(8, 16));
		pane.Add(btn.LeftPos(136, 80).TopPos(8, 16));
		pane.Add(drop.LeftPos(8, 120).TopPos(32, 16));

		split.Horz(grid, pane);
		win.Add(split.SizePos());

		// Paint the hierarchy onto the TUI screen surface
		screen.Invalidate();
		SystemDraw w;
		w.Clip(Rect(0, 0, 80 * cell.cx, 24 * cell.cy));
		win.Paint(w);
		w.End();

		// Audit screen cells: ensure no magenta error fill patterns ('?' on magenta)
		int errorCount = 0;
		for(int y = 0; y < 24; y++) {
			for(int x = 0; x < 80; x++) {
				const VTCell& c = screen.At(x, y);
				if(c.chr == '?' && c.paper == Magenta())
					errorCount++;
			}
		}
		Check(errorCount == 0, "No error graphics ('?' on magenta) rendered on screen");
	}

	// 7. Live Reskin Verification
	{
		ChTuiLightSkin();
		Check(!IsDark(SColorPaper()), "Switched to Light skin");
		Check(Button::StyleNormal().textcolor[CTRL_NORMAL].Resolved() == Black(), "Button text is black in Light skin");

		ChTuiAnsi16Skin();
		Check(screen.GetColorPolicy() == TuiScreen::COLOR_ANSI16, "Switched to ANSI 16 skin");

		ChTuiDarkSkin();
		Check(IsDark(SColorPaper()), "Reset back to Dark skin");
	}

	Cout() << "\nALL CHECKS PASSED\n";
}
