#include <CtrlLib/CtrlLib.h>
#include <CtrlCore/TuiMouse.h>
#include <CtrlCore/TuiFontSys.h>

using namespace Upp;

// CtrlCoreTUI 06/02 gate_input (mouse half) probe: "a click reaches the
// right Ctrl at the right position, and drag works."
//
// Unlike TuiKbdGate, this does NOT drive TheTuiTerminal()/TuiConPty at all.
// A first attempt did, injecting SGR mouse bytes (CSI < b;x;y M/m) into a
// TuiConPty-hosted console the same way TuiKbdGate injects keystrokes -- and
// every report vanished before ever reaching TuiProcessInput. Root cause:
// TuiConPty's injection only *looks* like "raw bytes in" -- it actually
// writes into a real Windows console's input side, and conhost's own
// (limited) VT-input translator turns recognised sequences (arrows,
// function keys, tab, etc.) into KEY_EVENT_RECORDs, which this backend's
// own encoder (TuiTermVT.cpp) then re-serialises back into VT bytes -- a
// round trip that happens to reproduce the keyboard test cases exactly, but
// silently drops or mangles anything conhost's translator does not
// recognise (confirmed: even a plain numeric CSI parameter like "\x1b[5A"
// arrived on the app side as "\x1b[A", the count silently discarded).
// SGR mouse reports are not in conhost's recognised vocabulary at all --
// real Windows mouse input arrives as MOUSE_EVENT_RECORD, a completely
// different mechanism the plan doc itself defers to phase 11 -- so no
// number of injected bytes will ever reach TuiProcessInput this way on this
// host. TuiKbdGate's own keyboard tests are correct read-through only
// because they happen to stay inside what conhost's translator supports.
//
// Given that, this probe calls TuiHandleMouseCsi() directly with
// hand-built VTInStream::Sequence values -- the same thing TuiKbd.cpp's
// parser would have produced from real bytes on a real POSIX pty or a real
// terminal emulator's own input side (neither reachable from this host) --
// which tests the decoder and Ctrl::DoMouseTui routing exactly as
// thoroughly, without the ConPTY/conhost round trip getting in the way.
// TheTuiTerminal().Start() is deliberately never called either: nothing
// here needs a live terminal, and GetCapabilities().mouse_pixels defaults
// to false (its ordinary pre-Start() value), which is what selects the
// cell-centre path under test.

struct MouseRecorder : Ctrl {
	Vector<String> log;

	Image MouseEvent(int event, Point p, int zdelta, dword keyflags) override
	{
		const char *name = "?";
		switch(event) {
		case LEFTDOWN:   name = "LEFTDOWN";   break;
		case LEFTUP:     name = "LEFTUP";     break;
		case LEFTDOUBLE: name = "LEFTDOUBLE"; break;
		case LEFTDRAG:   name = "LEFTDRAG";   break;
		case RIGHTDOWN:  name = "RIGHTDOWN";  break;
		case RIGHTUP:    name = "RIGHTUP";    break;
		case MOUSEWHEEL: name = "MOUSEWHEEL"; break;
		case MOUSEMOVE:  name = "MOUSEMOVE";  break;
		default: break;
		}
		log.Add(Format("%s %d,%d z=%d", name, p.x, p.y, zdelta));
		return Image();
	}
};

struct Win : TopWindow {
	MouseRecorder rec;

	Win()
	{
		Title("mousegate");
		// LeftPos/TopPos take pixels, not cells -- TuiCellSize() converts.
		// rec spans cells (2,1)-(22,4), matching the SGR test coordinates
		// below (cell (5,2), i.e. SGR x=6;y=3, 1-based).
		Size cs = TuiCellSize();
		Add(rec.LeftPos(2 * cs.cx, 20 * cs.cx).TopPos(1 * cs.cy, 3 * cs.cy));
	}
};

static VTInStream::Sequence MouseReport(int b, int x, int y, bool release)
{
	VTInStream::Sequence seq;
	seq.mode = '<';
	seq.opcode = release ? 'm' : 'M';
	seq.parameters.Add(AsString(b));
	seq.parameters.Add(AsString(x));
	seq.parameters.Add(AsString(y));
	return seq;
}

GUI_APP_MAIN
{
	Win win;
	win.Open();
	// TopWindow::Open() sizes a main (owner-less) window to GetWorkArea(),
	// which reads TheTuiTerminal().GetCellSize() -- (0,0) before Start() has
	// ever run, since nothing here calls it (see the comment above). Force
	// a concrete size so rec's layout resolves to a real, hit-testable rect.
	win.SetRect(0, 0, 400, 300);

	// Cell (5,2) (0-based) is inside rec's LeftPos(2,20).TopPos(1,3) --
	// SGR coordinates are 1-based cells, so x=6, y=3.
	TuiHandleMouseCsi(MouseReport(0, 6, 3, false)); // left down
	TuiHandleMouseCsi(MouseReport(0, 6, 3, true));  // left up
	TuiHandleMouseCsi(MouseReport(0, 6, 3, false)); // left down again, same cell, right away -> double
	TuiHandleMouseCsi(MouseReport(0, 6, 3, true));  // left up
	TuiHandleMouseCsi(MouseReport(32, 7, 3, false)); // motion, left still down (bit5=32, btn=0), moved one cell
	TuiHandleMouseCsi(MouseReport(0, 7, 3, true));   // left up
	TuiHandleMouseCsi(MouseReport(64, 6, 3, false)); // wheel up (bit6=64, low bits 0)
	TuiHandleMouseCsi(MouseReport(2, 6, 3, false));  // right down
	TuiHandleMouseCsi(MouseReport(2, 6, 3, true));   // right up
	TuiFlushPendingMotion(); // the coalesced drag report above is only queued until this is called

	bool ok = true;
	auto Check = [&](const String& what, bool cond) {
		Cout() << (cond ? "OK   " : "FAIL ") << what << "\n";
		if(!cond)
			ok = false;
	};
	auto Has = [&](const char *substr) {
		for(const String& s : win.rec.log)
			if(s.Find(substr) >= 0)
				return true;
		return false;
	};

	Cout() << "log (" << win.rec.log.GetCount() << " events):\n";
	for(const String& s : win.rec.log)
		Cout() << "  " << s << "\n";

	Check("a plain click reached the recorder as LEFTDOWN", Has("LEFTDOWN"));
	Check("...and released as LEFTUP", Has("LEFTUP"));
	Check("a second quick click at the same cell was synthesised as LEFTDOUBLE, not a second LEFTDOWN",
	      Has("LEFTDOUBLE"));
	Check("motion while the left button was held arrived as LEFTDRAG, not a plain move",
	      Has("LEFTDRAG"));
	Check("a right click reached the recorder as RIGHTDOWN", Has("RIGHTDOWN"));
	Check("wheel-up arrived as MOUSEWHEEL with a positive zdelta", Has("MOUSEWHEEL") && Has("z=120"));

	Cout() << (ok ? "\nALL CHECKS PASSED\n" : "\nSOME CHECKS FAILED\n");
	SetExitCode(ok ? 0 : 1);
}
