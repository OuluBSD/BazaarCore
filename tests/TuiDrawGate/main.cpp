#include <CtrlLib/CtrlLib.h>
#include <CtrlCore/TuiDraw.h>

using namespace Upp;

// CtrlCoreTUI 04/01 gate_text probe: a Label's text appears in the right
// cells, with the right colours, clipped correctly.
//
// Unlike TuiTerminalGate/TuiScreenGate, this never touches TheTuiTerminal()
// at all: gate_text is about Ctrl::Paint becoming cells, not about terminal
// I/O (already covered by gate_raw/gate_flush), so TheTuiScreen() is sized
// by hand and inspected directly -- no console, no ConPTY, runs anywhere.
//
// Ctrl::UpdateArea/UpdateArea0/CtrlPaint (the real per-Ctrl paint dispatch
// with automatic clip/offset setup) are private to Ctrl -- there is no real
// window behind this backend until phase 05 anyway (TuiWnd.cpp/TuiTop.cpp
// are still gate_flag stubs), so this probe drives the one public entry
// point, Ctrl::Paint(Draw&), directly and sets up Clipoff/End itself,
// exactly mirroring what UpdateArea0 would have done for a single widget.
// No explicit Begin() before a Clipoff(): ClipoffOp pushes its own restore
// point (TuiDraw.cpp), matching what CtrlDraw.cpp's own CtrlPaint relies on
// (Offset/Clipoff calls with no preceding Begin(), one End() each).

static bool ScanRowForText(TuiScreen& screen, int y, int x0, int x1, const char *text)
{
	int n = (int)strlen(text);
	for(int x = x0; x + n <= x1; x++) {
		bool match = true;
		for(int i = 0; i < n; i++)
			if(screen.At(x + i, y).chr != (dword)(byte)text[i]) {
				match = false;
				break;
			}
		if(match)
			return true;
	}
	return false;
}

GUI_APP_MAIN
{
	bool ok = true;
	auto Check = [&](const String& what, bool cond) {
		Cout() << (cond ? "OK   " : "FAIL ") << what << "\n";
		if(!cond)
			ok = false;
	};

	TuiScreen& screen = TheTuiScreen();
	screen.SetSize(Size(40, 10));
	Size cell = TuiCellSize();

	SystemDraw draw;

	// --- a Label, with a background rect painted first (text is transparent) ---
	Label lbl;
	lbl.SetLabel("Hello, TUI!");
	lbl.SetInk(Color(255, 255, 0));
	Rect widget_cells(2, 1, 22, 2); // 20x1 cells at (2,1)
	Rect widget_px(widget_cells.left * cell.cx, widget_cells.top * cell.cy,
	               widget_cells.right * cell.cx, widget_cells.bottom * cell.cy);
	lbl.SetRect(0, 0, widget_px.GetWidth(), widget_px.GetHeight());

	draw.Clipoff(widget_px);
	draw.DrawRect(0, 0, widget_px.GetWidth(), widget_px.GetHeight(), Color(0, 0, 80));
	lbl.Paint(draw);
	draw.End();

	Check("Label text appears somewhere in its cell row",
	      ScanRowForText(screen, widget_cells.top, widget_cells.left, widget_cells.right, "Hello, TUI!"));

	bool ink_ok = false;
	for(int x = widget_cells.left; x < widget_cells.right; x++)
		if(screen.At(x, widget_cells.top).chr == 'H') {
			ink_ok = screen.At(x, widget_cells.top).ink == Color(255, 255, 0);
			break;
		}
	Check("The text's ink is the colour SetInk() asked for", ink_ok);

	bool paper_ok = true;
	for(int x = widget_cells.left; x < widget_cells.right; x++)
		if(screen.At(x, widget_cells.top).paper != Color(0, 0, 80)) {
			paper_ok = false;
			break;
		}
	Check("DrawRect behind the label set paper on every covered cell", paper_ok);

	bool outside_untouched = screen.At(0, 0).IsNullInstance() && screen.At(widget_cells.right, widget_cells.top).IsNullInstance();
	Check("Cells outside the widget's Clipoff rect were not touched", outside_untouched);

	// --- nested Clipoff: paint the same label into a narrower window and
	// verify only the visible slice lands, the rest is truncated ---
	screen.Fill(Rect(Point(0, 0), screen.GetSize()), VTCell(), VTCell::FILL_NORMAL); // clear
	Rect narrow_cells(0, 3, 5, 4); // only 5 cells wide -- "Hello, TUI!" cannot fit
	Rect narrow_px(narrow_cells.left * cell.cx, narrow_cells.top * cell.cy,
	               narrow_cells.right * cell.cx, narrow_cells.bottom * cell.cy);
	Label lbl2;
	lbl2.SetLabel("Hello, TUI!");
	lbl2.SetRect(0, 0, widget_px.GetWidth(), widget_px.GetHeight()); // full label size, wider than the clip

	draw.Clipoff(Rect(0, narrow_cells.top * cell.cy, 400, narrow_cells.top * cell.cy + cell.cy)); // outer, room for the full label
	draw.Clipoff(RectC(0, 0, narrow_cells.GetWidth() * cell.cx, cell.cy)); // inner, narrower: the nested Clipoff under test
	lbl2.Paint(draw);
	draw.End();
	draw.End();

	bool nothing_beyond_clip = true;
	for(int x = narrow_cells.right; x < 12; x++)
		if(!screen.At(x, narrow_cells.top).IsNullInstance()) {
			nothing_beyond_clip = false;
			break;
		}
	Check("A nested Clipoff truncates text at the inner (narrower) boundary, not the outer one",
	      nothing_beyond_clip);

	bool something_before_clip = false;
	for(int x = narrow_cells.left; x < narrow_cells.right; x++)
		if(!screen.At(x, narrow_cells.top).IsNullInstance())
			something_before_clip = true;
	Check("...but what fits inside the narrow clip did get painted", something_before_clip);

	Cout() << (ok ? "\nALL CHECKS PASSED\n" : "\nSOME CHECKS FAILED\n");
	SetExitCode(ok ? 0 : 1);
}
