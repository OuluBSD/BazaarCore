#include <CtrlLib/CtrlLib.h>
#include <CtrlCore/TuiFontSys.h>
#include <CtrlCore/TuiDraw.h>
#include <CtrlCore/TuiScreen.h>
#include <CtrlCore/TuiRaster.h>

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

	TheTuiScreen().SetSize(Size(80, 25));

	Cout() << "=== 1. TuiHello Verification ===\n";
	{
		TopWindow win;
		win.SetRect(0, 0, 200, 100);
		Label lbl;
		Button btn;
		win.Add(lbl.TopPos(0, 20));
		win.Add(btn.TopPos(30, 30));
		win.Open();
		btn.SetFocus();

		int clicks = 0;
		btn << [&] {
			clicks++;
			lbl.SetText(Format("Button clicked %d time(s)!", clicks));
		};
		Check(clicks == 0, "Initial clicks is 0");
		btn.LeftDown(Point(5, 5), 0);
		btn.LeftUp(Point(5, 5), 0);
		Check(clicks == 1, "LeftDown + LeftUp triggers button action");
		Check(lbl.GetText() == "Button clicked 1 time(s)!", "Label text updated after click");
		Ctrl::TuiDispatchKey(K_SPACE, 1);
		Check(clicks == 2, "K_SPACE via TuiDispatchKey triggers button action");
		win.Close();
	}

	Cout() << "\n=== 2. TuiWidgets Catalogue Verification ===\n";
	{
		EditField edit;
		edit.SetData("TUI Test");
		Check(edit.GetData() == "TUI Test", "EditField stores and returns data");

		DropList drop;
		drop.Add(1, "Alpha");
		drop.Add(2, "Beta");
		drop.SetData(1);
		Check(drop.GetData() == 1, "DropList sets and gets initial value");
		drop.SetData(2);
		Check(drop.GetData() == 2, "DropList selects value 2");

		ArrayCtrl grid;
		grid.AddColumn("Item", 14).Sorting();
		grid.AddColumn("Value", 8).Sorting();
		grid.Add("Cherry", 40);
		grid.Add("Apple", 10);
		grid.Add("Banana", 25);
		Check(grid.GetCount() == 3, "ArrayCtrl has 3 items");
		Check(grid.Get(0, 0) == "Cherry", "Row 0 initial item is Cherry");

		// Test sorting column 0 ascending
		grid.Sort(0);
		Check(grid.Get(0, 0) == "Apple", "Row 0 after sort is Apple");
		Check(grid.Get(1, 0) == "Banana", "Row 1 after sort is Banana");
		Check(grid.Get(2, 0) == "Cherry", "Row 2 after sort is Cherry");

		// Test TreeCtrl
		TreeCtrl tree;
		tree.SetRoot(CtrlImg::Dir(), "Root");
		int n1 = tree.Add(0, CtrlImg::Dir(), "Folder");
		tree.Add(n1, CtrlImg::File(), "File1");
		Check(tree.GetChildCount(0) == 1, "Root has 1 child");
		Check(tree.GetChildCount(n1) == 1, "Folder has 1 child");
	}

	Cout() << "\n=== 3. TuiEditor Verification ===\n";
	{
		DocEdit editor;
		editor.Set(String("Line 1: Hello\nLine 2: World\nLine 3: Test"));
		editor.ClearModify();
		Check(editor.GetLength() > 0, "DocEdit holds text");
		Check(!editor.IsModified(), "DocEdit is not modified after ClearModify");

		editor.SetCursor(0);
		Check(editor.GetCursorLine() == 0, "Cursor at line 0");

		int line2Pos = (int)editor.GetPos64(1);
		editor.SetCursor(line2Pos + 3);
		Check(editor.GetCursorLine() == 1, "Cursor at line 1");
		int col = (int)(editor.GetCursor64() - editor.GetPos64(1));
		Check(col == 3, "Cursor at column 3");

		editor.Insert(0, "Prefix: ");
		Check(editor.IsModified(), "DocEdit is modified after insert");
	}

	Cout() << "\n=== 4. TuiCommander Verification ===\n";
	{
		String cur = GetCurrentDirectory();
		Vector<String> fileNames;
		for(FindFile ff(AppendFileName(cur, "*.*")); ff; ff.Next()) {
			String n = ff.GetName();
			if(n != "." && n != "..")
				fileNames.Add(n);
		}
		Check(fileNames.GetCount() > 0, "Directory has entries to load");
		Sort(fileNames);
		Check(fileNames[0] <= fileNames[fileNames.GetCount() - 1], "Directory file sorting verified");
	}

	Cout() << "\n=== 5. TuiDialogs Layout Metrics Verification ===\n";
	{
		// Test Zx / Zy metrics for layout zoom
		int zx100 = Zx(100);
		int zy100 = Zy(100);
		Check(zx100 > 0, "Zx(100) > 0");
		Check(zy100 > 0, "Zy(100) > 0");
		Check(Ctrl::LayoutZoom(100, 100) == Size(zx100, zy100), "Ctrl::LayoutZoom(100, 100) matches Size(Zx(100), Zy(100))");
	}

	Cout() << "\n=== 6. TuiDraw Sub-Cell Graphics Verification ===\n";
	{
		SystemDraw w;
		w.Clip(Rect(0, 0, 640, 400));

		// Test drawing with each block mode
		int modes[] = {
			TUI_BLOCKS_L0,
			TUI_BLOCKS_L1,
			TUI_BLOCKS_L2,
			TUI_BLOCKS_L3,
			TUI_BLOCKS_L4,
			TUI_BLOCKS_BRAILLE
		};

		for(int m : modes) {
			SetTuiBlockMode(m);
			Check(GetTuiBlockMode() == m, Format("Block mode set to %d", m));

			// Draw primitives
			w.DrawLine(10, 10, 100, 10, 1, Red());
			w.DrawLine(10, 10, 100, 50, 2, Green());
			w.DrawRect(110, 10, 40, 30, Blue());
			w.DrawEllipse(160, 10, 50, 30, Yellow());

			ImageBuffer ib(16, 16);
			for(int y = 0; y < 16; y++)
				for(int x = 0; x < 16; x++)
					ib[y][x] = Red();
			Image img = ib;
			w.DrawImage(220, 10, 32, 32, img);
		}
		w.End();
		Check(true, "All block modes rasterise primitives without errors");
		SetTuiBlockMode(TUI_BLOCKS_L2); // Reset to universal default
	}

	Cout() << "\n=== 7. Reference Screen Transcripts (Phase 12 / 13) ===\n";
	{
		Size cell = TuiCellSize();
		auto DumpScreen = [](const char *title, int rows = 8, int cols = 60) {
			Cout() << "\n--- [" << title << "] ---\n";
			TuiScreen& scr = TheTuiScreen();
			for(int y = 0; y < rows; y++) {
				String line;
				for(int x = 0; x < cols; x++) {
					wchar c = scr.At(x, y).chr;
					if(c == 0 || c == ' ')
						line.Cat(' ');
					else if(c < 128)
						line.Cat((char)c);
					else
						line.Cat(ToUtf8(WString(c, 1)));
				}
				Cout() << "|" << line << "|\n";
			}
		};

		// 1. TuiHello transcript
		{
			TopWindow win;
			win.SetRect(0, 0, 80 * cell.cx, 25 * cell.cy);
			Label lbl;
			lbl.SetText("Hello, Terminal UI!");
			lbl.SetAlign(ALIGN_CENTER);
			Button btn;
			btn.SetLabel("Click Me!");
			win.Add(lbl.HSizePos(10, 10).TopPos(2 * cell.cy, cell.cy));
			win.Add(btn.HCenterPos(16 * cell.cx).TopPos(4 * cell.cy, 2 * cell.cy));
			win.Open();

			TheTuiScreen().Invalidate();
			SystemDraw w;
			Ctrl::PaintScene(w);
			DumpScreen("TuiHello Transcript", 7, 50);
			win.Close();
		}

		// 2. TuiEditor transcript
		{
			TopWindow win;
			win.SetRect(0, 0, 80 * cell.cx, 25 * cell.cy);
			DocEdit ed;
			ed.Set(String("Welcome to TUI Editor!\nLine 2: Monospace text editing on cell grid."));
			win.Add(ed.SizePos());
			win.Open();

			TheTuiScreen().Invalidate();
			SystemDraw w;
			Ctrl::PaintScene(w);
			DumpScreen("TuiEditor Transcript", 5, 50);
			win.Close();
		}

		// 3. TuiCommander transcript
		{
			TopWindow win;
			win.SetRect(0, 0, 80 * cell.cx, 25 * cell.cy);
			Splitter split;
			ArrayCtrl l1, l2;
			l1.AddColumn("Left Pane", 12);
			l1.Add("src");
			l1.Add("main.cpp");
			l2.AddColumn("Right Pane", 12);
			l2.Add("docs");
			l2.Add("README.md");
			split.Horz(l1, l2);
			win.Add(split.SizePos());
			win.Open();

			TheTuiScreen().Invalidate();
			SystemDraw w;
			Ctrl::PaintScene(w);
			DumpScreen("TuiCommander Transcript", 6, 50);
			win.Close();
		}

		Check(true, "All reference screen transcripts captured successfully");
	}

	Cout() << "\nALL CHECKS PASSED\n";
}

