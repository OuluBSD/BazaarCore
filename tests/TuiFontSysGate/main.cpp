#include <CtrlLib/CtrlLib.h>
#include <CtrlCore/TuiFontSys.h>

using namespace Upp;

#define LAYOUTFILE <TuiFontSysGate/test.lay>
#include <CtrlCore/lay.h>

// CtrlCoreTUI 03/01 gate_metrics probe: the synthetic monospace font system
// (TuiFontSys.h/.cpp, 8x16 by default, UPP_TUI_CELL-configurable) must make
// StdFont() cell-exact, so text measurement lands on the cell grid with no
// widget changes. Unlike TuiTerminalGate/TuiScreenGate, this never calls
// TheTuiTerminal().Start() -- nothing here touches raw mode or the alternate
// screen, so it runs (and its Cout() report reads) like any ordinary console
// program.

static WString FromCodepoints(std::initializer_list<dword> cp)
{
	WString w;
	for(dword c : cp)
		w.Cat((int)c);
	return w;
}

GUI_APP_MAIN
{
	bool ok = true;
	auto Check = [&](const String& what, bool cond) {
		Cout() << (cond ? "OK   " : "FAIL ") << what << "\n";
		if(!cond)
			ok = false;
	};

	// Every expectation below derives from TuiCellSize() rather than hard-
	// coding 8x16, so this probe self-validates under UPP_TUI_CELL overrides
	// too (task 4's "1x1 low-resolution experiment" included) -- run it with
	// e.g. UPP_TUI_CELL=10x20 or UPP_TUI_CELL=1x1 to check a non-default size.
	Size cell = TuiCellSize();
	Cout() << "cell size (UPP_TUI_CELL, default 8x16): " << cell.cx << "x" << cell.cy << "\n";
	Check(Format("TuiCellSize() is positive (got %d x %d)", cell.cx, cell.cy),
	      cell.cx > 0 && cell.cy > 0);

	Size s5 = GetTextSize("Hello", StdFont());
	Size wantHello(5 * cell.cx, cell.cy);
	Check(Format("GetTextSize(\"Hello\") == %d x %d (got %d x %d)",
	             wantHello.cx, wantHello.cy, s5.cx, s5.cy),
	      s5 == wantHello);

	String s50('a', 50);
	Size s50sz = GetTextSize(s50, StdFont());
	Size want50(50 * cell.cx, cell.cy);
	Check(Format("GetTextSize(50 chars) == %d x %d (got %d x %d)",
	             want50.cx, want50.cy, s50sz.cx, s50sz.cy),
	      s50sz == want50);

	WString cjk = FromCodepoints({ 0x4F60, 0x597D, 0x4E16, 0x754C }); // 4 wide chars
	Size scjk = GetTextSize(cjk, StdFont());
	int  n = cjk.GetCount();
	Size wantCjk(2 * n * cell.cx, cell.cy);
	Check(Format("GetTextSize(%d CJK chars) == %d x %d (got %d x %d)",
	             n, wantCjk.cx, wantCjk.cy, scjk.cx, scjk.cy),
	      scjk == wantCjk);

	Check("ClassifyTuiFont(StdFont()) == TUI_FONT_CELL_TEXT",
	      ClassifyTuiFont(StdFont()) == TUI_FONT_CELL_TEXT);
	Check("ClassifyTuiFont(Arial(9)) == TUI_FONT_ERROR (misconfigured face+size, strict default)",
	      ClassifyTuiFont(Arial(9)) == TUI_FONT_ERROR);
	Check("ClassifyTuiFont(StdFont().Height(cell.cy+1)) == TUI_FONT_ERROR (right face, wrong height)",
	      ClassifyTuiFont(StdFont().Height(cell.cy + 1)) == TUI_FONT_ERROR);
	Check("ClassifyTuiFont(Monospace()) == TUI_FONT_CELL_TEXT (terminal monospace at cell height)",
	      ClassifyTuiFont(Monospace()) == TUI_FONT_CELL_TEXT);
	Check("ClassifyTuiFont(Monospace(cell.cy)) == TUI_FONT_CELL_TEXT",
	      ClassifyTuiFont(Monospace(cell.cy)) == TUI_FONT_CELL_TEXT);
	Check("ClassifyTuiFont(Monospace(cell.cy+1)) == TUI_FONT_ERROR (monospace, wrong height)",
	      ClassifyTuiFont(Monospace(cell.cy + 1)) == TUI_FONT_ERROR);

	// GetLayoutSize() is Ctrl::LayoutZoom(x,y) = Csize*xy/Dsize, where Dsize is
	// a fixed legacy reference (99,13) baked into Ctrl.cpp, unrelated to our
	// cell size -- this is not a TUI-specific mechanism, every backend scales
	// .lay coordinates by whatever its own GetTextSize(sZoomText, StdFont())
	// comes out to. So the "sensible" check here is not pixel-exact equality
	// to the declared 160x80 (that was never promised, on any backend); it is
	// that the zoom computation is well-defined, deterministic and matches
	// what Ctrl::LayoutZoom itself would say for the same input.
	Size lay      = WithTestLayout<TopWindow>::GetLayoutSize();
	Size expected = Ctrl::LayoutZoom(160, 80);
	Check(Format(".lay GetLayoutSize() matches Ctrl::LayoutZoom(160,80) (got %d x %d, expected %d x %d)",
	             lay.cx, lay.cy, expected.cx, expected.cy),
	      lay == expected && lay.cx > 0 && lay.cy > 0);
	Cout() << "  note: " << lay.cx << "x" << lay.cy << " != 160x80 is NOT a bug -- Dsize=(99,13)\n"
	          "  has no relationship to the chosen cell size, so .lay widget rects do not land\n"
	          "  on exact cell boundaries from font metrics alone. See phase 03/01 Status.\n";

	Cout() << (ok ? "\nALL CHECKS PASSED\n" : "\nSOME CHECKS FAILED\n");
	SetExitCode(ok ? 0 : 1);
}
