#include <CtrlLib/CtrlLib.h>
#include <CtrlCore/TuiTerminal.h>
#include <CtrlCore/TuiScreen.h>

using namespace Upp;

// CtrlCoreTUI 02/02 gate_flush probe. Fills a TuiScreen by hand (checkerboard,
// a styled text line, a wide-character line, a full-RGB gradient row), flushes
// it to the real terminal, then flushes again with no changes and reports byte
// counts for both -- the gate's own condition is "repeated flushes with no
// change emit near-zero bytes".
//
// Non-interactive by design: unlike gate_raw (TuiTerminalGate), there is
// nothing here that needs a human watching a live screen. Run it under
// TuiConPty to capture the pattern the terminal actually receives, or run it
// directly in a console to see the fills; either way it prints its report to
// the normal screen after Stop(), same transcript-after-Stop() pattern as
// TuiTerminalGate.

class TuiGate : public TopWindow {
public:
	TuiGate() { Title("screen_gate"); }
};

// Wraps the real TuiTerminal to count what TuiScreen::Flush() actually sends,
// without TuiScreen needing to know it is being measured.
struct CountingTerminal : TuiTerminal {
	TuiTerminal& t;
	int64        put_bytes = 0;
	int          put_calls = 0;
	String       last_put; // exact bytes of the most recent Put(), for wire-format checks

	CountingTerminal(TuiTerminal& t_) : t(t_) {}

	bool  Start() override                                   { return t.Start(); }
	void  Stop() override                                    { t.Stop(); }
	const TuiCapabilities& GetCapabilities() const override   { return t.GetCapabilities(); }
	Size  GetCellSize() override                              { return t.GetCellSize(); }
	void  Put(const String& bytes) override                   { put_bytes += bytes.GetCount(); put_calls++; last_put = bytes; t.Put(bytes); }
	void  Sync() override                                     { t.Sync(); }
	void  SetCursor(Point cell, bool visible) override         { t.SetCursor(cell, visible); }
	bool  WaitInput(int ms) override                           { return t.WaitInput(ms); }
	String ReadInput() override                                { return t.ReadInput(); }
	void  WakeUp() override                                    { t.WakeUp(); }
};

// conhost re-renders whatever we send through its own VT serializer (always
// 24-bit) when relaying ConPTY output, so a ConPTY capture cannot show which
// wire format we actually used -- only that the resulting colour was right.
// This counts the literal escape-code shapes in what TuiScreen handed to
// Put(), which is what actually proves the 256/16-colour emitters fire.
static int CountOccurrences(const String& hay, const char *needle)
{
	int n = 0, from = 0, len = (int)strlen(needle);
	for(;;) {
		int i = hay.Find(needle, from);
		if(i < 0)
			break;
		n++;
		from = i + len;
	}
	return n;
}

static WString FromCodepoints(std::initializer_list<dword> cp)
{
	WString w;
	for(dword c : cp)
		w.Cat((int)c);
	return w;
}

GUI_APP_MAIN
{
	TuiGate gate; // Ctrl::Ctrl() ONCELOCK init, same reason as TuiTerminalGate

	CountingTerminal term(TheTuiTerminal());
	if(!term.Start()) {
		Cout() << "screen_gate: Start() failed -- stdin/stdout is not a console\n";
		SetExitCode(1);
		return;
	}

	TuiScreen screen;
	Size cells = term.GetCellSize();
	screen.SetSize(cells);

	for(int y = 0; y < cells.cy; y++)
		for(int x = 0; x < cells.cx; x++) {
			VTCell c;
			c.chr = ' ';
			c.paper = (x + y) % 2 ? Color(40, 40, 40) : Color(200, 200, 200);
			screen.At(x, y) = c;
		}

	VTCell text_style;
	text_style.ink = Color(255, 255, 0);
	text_style.paper = Color(0, 0, 80);
	text_style.Bold();
	screen.PutText(Point(1, 0), WString("Hello, TuiScreen -- gate_flush"), text_style);

	VTCell wide_style;
	wide_style.ink = Color(255, 255, 255);
	if(cells.cy > 1)
		screen.PutText(Point(1, 1), FromCodepoints({ 0x4F60, 0x597D, 0x4E16, 0x754C }), wide_style);

	if(cells.cy > 2) {
		int gy = 2;
		for(int x = 0; x < cells.cx; x++) {
			VTCell c;
			c.chr = ' ';
			int v = cells.cx > 1 ? x * 255 / (cells.cx - 1) : 0;
			c.paper = Color(v, 255 - v, (v * 3) % 256);
			screen.At(x, gy) = c;
		}
	}

	screen.Flush(term);
	int64 first_bytes = term.put_bytes;
	int   first_calls = term.put_calls;
	String first_put = term.last_put; // shapes reported later; later flushs overwrite last_put

	screen.Flush(term); // nothing changed
	int64 second_bytes = term.put_bytes - first_bytes;
	int   second_calls = term.put_calls - first_calls;

	// Scroll absorption (2027-01-02): move every row up by one -- what a streaming
	// transcript does each time a line scrolls off -- give the fresh bottom row real
	// content, and require the flush to ride a single SU scroll plus a rewritten edge
	// band instead of re-sending the whole grid.
	int64 scroll_bytes = 0, after_bytes = 0;
	bool  scroll_rides_su = false, scroll_small = false, settles_zero = false;
	if(cells.cy > 8) {
		Vector<VTCell> snapshot(cells.cx * cells.cy);
		for(int y = 0; y < cells.cy; y++)
			for(int x = 0; x < cells.cx; x++)
				snapshot[y * cells.cx + x] = screen.At(x, y);
		for(int y = 0; y + 1 < cells.cy; y++)
			for(int x = 0; x < cells.cx; x++)
				screen.At(x, y) = snapshot[(y + 1) * cells.cx + x];
		VTCell fresh;
		fresh.chr = ' ';
		fresh.ink = Color(255, 0, 255);
		fresh.paper = Color(0, 60, 0);
		screen.PutText(Point(0, cells.cy - 1), WString("scroll probe"), fresh);

		int64 pre = term.put_bytes;
		int   calls_pre = term.put_calls;
		screen.Flush(term);
		scroll_bytes = term.put_bytes - pre;
		scroll_rides_su = term.last_put.Find("\x1b[1S") >= 0;
		scroll_small = scroll_bytes * 4 < first_bytes; // strictly less than a quarter of the full paint
		Cout() << "  scroll flush: " << (int)scroll_bytes << " bytes vs " << (int)first_bytes
		       << " full paint, SU code=" << (int)scroll_rides_su
		       << ", Put() calls=" << (term.put_calls - calls_pre) << "\n";

		int64 pre2 = term.put_bytes;
		screen.Flush(term); // shown must have caught up -> idle again
		after_bytes = term.put_bytes - pre2;
		settles_zero = after_bytes == 0;
	}

	term.Stop();

	const TuiCapabilities& caps = term.GetCapabilities();
	Cout() << "screen_gate: cells=" << cells.cx << 'x' << cells.cy
	       << " colors=" << caps.colors << " sync_output=" << (int)caps.sync_output << "\n"
	       << "  first flush:  " << (int)first_bytes  << " bytes, " << first_calls  << " Put() call(s)\n"
	       << "  second flush: " << (int)second_bytes << " bytes, " << second_calls << " Put() call(s)"
	       << (second_bytes == 0 ? " (zero bytes, no-op as required)\n"
	          : second_calls <= 1 && second_bytes < 32 ? " (near-zero, sync wrapper only)\n"
	          : " -- UNEXPECTED, gate_flush requires near-zero on an unchanged flush\n")
	       << "  wire shapes in first flush -- 8;2;(24-bit): " << CountOccurrences(first_put, "8;2;")
	       << "  8;5;(256-cube/ramp): " << CountOccurrences(first_put, "8;5;")
	       << "  [40m: " << CountOccurrences(first_put, "[40m")
	       << "  [47m: " << CountOccurrences(first_put, "[47m")
	       << "\n";

	if(cells.cy > 8) {
		bool ok = scroll_rides_su && scroll_small && settles_zero;
		Cout() << (ok ? "SCROLL ABSORPTION PASS" : "SCROLL ABSORPTION FAIL")
		       << " (su=" << (int)scroll_rides_su << " small=" << (int)scroll_small
		       << " settles_zero=" << (int)settles_zero
		       << " after=" << (int)after_bytes << ")\n";
		if(!ok)
			SetExitCode(1);
	}
}
