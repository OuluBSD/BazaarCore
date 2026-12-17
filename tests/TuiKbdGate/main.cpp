#include <CtrlLib/CtrlLib.h>
#include <CtrlCore/TuiTerminal.h>
#include <CtrlCore/TuiDraw.h>

using namespace Upp;

// CtrlCoreTUI 06/01 gate_input (keyboard half) probe: "a key reaches the
// right Ctrl with the right modifiers." Run under TuiConPty with a scripted
// byte sequence -- this is the one probe in this phase series that needs a
// real terminal driving real decoded input, not a hand-built scene.
//
// Tab order is Add() order: ed1 -> ed2 -> ed3 -> rec -> (wraps to ed1).

struct KeyRecorder : Ctrl {
	Vector<dword> keys;
	bool Key(dword key, int count) override
	{
		keys.Add(key);
		return true; // consumed, so it never reaches an accelerator scan
	}
};

struct Win : TopWindow {
	EditField   ed1, ed2, ed3;
	KeyRecorder rec;

	Win()
	{
		Title("kbdgate");
		Add(ed1.LeftPos(2, 30).TopPos(1, 1));
		Add(ed2.LeftPos(2, 30).TopPos(3, 1));
		Add(ed3.LeftPos(2, 30).TopPos(5, 1));
		Add(rec.LeftPos(2, 30).TopPos(7, 1));
	}
};

GUI_APP_MAIN
{
	if(!TheTuiTerminal().Start()) {
		Cout() << "gate_input: Start() failed -- stdin/stdout is not a console\n";
		SetExitCode(1);
		return;
	}

	Win win;
	win.Open();
	win.ed1.SetFocus();

	// TuiConPty sleeps ~1.5s before writing its script (giving the child time
	// to finish its own startup capability probes -- OSC 11/kitty-keys
	// queries, phase 01), so the close timer must run well past that, not
	// just past the 25ms escape-ambiguity timeout (UPP_TUI_ESC_DELAY) the
	// script's own trailing lone ESC is there to exercise.
	SetTimeCallback(3000, [&] { win.Close(); });
	win.Run();

	String pasted = ~win.ed3.GetData();
	WString t1 = win.ed1.GetData();
	WString t2 = win.ed2.GetData();

	TheTuiTerminal().Stop();

	bool ok = true;
	auto Check = [&](const String& what, bool cond) {
		Cout() << (cond ? "OK   " : "FAIL ") << what << "\n";
		if(!cond)
			ok = false;
	};
	auto HasKey = [&](dword k) { return FindIndex(win.rec.keys, k) >= 0; };

	Check("typing landed in the first EditField (got '" + ToUtf8(t1) + "')", t1 == WString("hello"));
	Check("Tab moved focus to the second EditField before the rest typed (got '" + ToUtf8(t2) + "')",
	      t2 == WString("world"));
	Check("bracketed paste (CSI 200~...201~) arrived in the third EditField as one insert (got '" + pasted + "')",
	      pasted == "pasted");
	Check("Ctrl+C reached the focused Ctrl as an ordinary K_CTRL|'C' key (GUI semantics, not a forced quit)",
	      HasKey(K_CTRL | 'C'));
	Check("Up arrow (CSI A) decoded as K_UP", HasKey(K_UP));
	Check("F1 (SS3 P, unmodified) decoded as K_F1", HasKey(K_F1));
	Check("a lone Escape with nothing following resolved to K_ESCAPE after the timeout",
	      HasKey(K_ESCAPE));

	Cout() << (ok ? "\nALL CHECKS PASSED\n" : "\nSOME CHECKS FAILED\n");
	SetExitCode(ok ? 0 : 1);
}
