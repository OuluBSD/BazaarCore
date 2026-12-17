#include <CtrlLib/CtrlLib.h>
#include <CtrlCore/TuiTerminal.h>
#include <CtrlCore/TuiDraw.h>

using namespace Upp;

// CtrlCoreTUI 05/01 gate_window probe: the main window fills the terminal,
// repaints on resize, and a modal dialog opens centred above it.
//
// Real key/mouse dispatch is phase 06's job (TuiWnd.cpp's ProcessEvent only
// drains input for resize detection and the Ctrl+C-quits-this-loop-level
// decision documented there), so this probe cannot click a button or type
// into a field. Instead it drives the modal open/close from SetTimeCallback,
// which doubles as this task's own risk test: "Ctrl::EndLoop from a timer
// callback" and "modal dialogs opened from modal dialogs" (opening the modal
// itself happens from a timer callback fired inside the main loop).
//
// Run under TuiConPty with a script like "RESIZE;\x03" to test resize reflow
// (the RESIZE; prefix resizes the pseudoconsole before anything else) and
// the Ctrl+C-quits-the-loop decision in the same pass.

struct ModalDlg : TopWindow {
	Label  lbl;
	Button ok;

	ModalDlg()
	{
		Title("modal");
		CenterOwner();
		lbl.SetLabel("Modal dialog");
		ok.SetLabel("OK");
		Add(lbl.LeftPos(2, 30).TopPos(1, 1));
		Add(ok.LeftPos(2, 10).TopPos(3, 1));
		Acceptor(ok, IDOK);
		SetRect(0, 0, 34 * 8, 5 * 16); // 34x5 cells; Open() centres it since left==top==0
	}
};

struct MainWin : TopWindow {
	Label lbl;

	MainWin()
	{
		Title("gate_window");
		lbl.SetLabel("Hello, TUI window!");
		Add(lbl.HSizePos(2, 2).VSizePos(1, 1));
	}
};

GUI_APP_MAIN
{
	if(!TheTuiTerminal().Start()) {
		Cout() << "gate_window: Start() failed -- stdin/stdout is not a console\n";
		SetExitCode(1);
		return;
	}

	MainWin win;
	bool    modal_opened = false;
	bool    modal_closed = false;
	int     modal_result = -1;

	ModalDlg dlg;
	SetTimeCallback(60, [&] {
		modal_opened = true;
		SetTimeCallback(60, [&] { dlg.Close(); modal_closed = true; });
		modal_result = dlg.Execute();
	});
	// CtrlCoreTUI 06/01 changed Ctrl+C from force-quitting a loop level to an
	// ordinary K_CTRL|'C' key dispatch (see TuiWnd.cpp's Ctrl::ProcessEvent),
	// so this probe can no longer rely on a scripted \x03 to end win.Run() --
	// close it from a timer instead, same as the modal.
	SetTimeCallback(150, [&] { win.Close(); });

	win.Run();

	Size cellsz_at_exit = TheTuiTerminal().GetCellSize();
	Rect winrect_at_exit = win.GetRect();

	TheTuiTerminal().Stop();

	bool ok = true;
	auto Check = [&](const String& what, bool cond) {
		Cout() << (cond ? "OK   " : "FAIL ") << what << "\n";
		if(!cond)
			ok = false;
	};

	Size cell = TuiCellSize();
	Rect expect_full(0, 0, cellsz_at_exit.cx * cell.cx, cellsz_at_exit.cy * cell.cy);
	{
		String got, want;
		got << winrect_at_exit;
		want << expect_full;
		Check("main window fills the terminal (got " + got + ", expected " + want + ")",
		      winrect_at_exit == expect_full);
	}
	Check("the modal was opened (SetTimeCallback fired inside the main loop)", modal_opened);
	Check("the modal was closed from a *second* timer callback while its own "
	      "nested EventLoop was running (this task's own 'Ctrl::EndLoop from "
	      "a timer callback' risk)", modal_closed);
	Check(Format("Execute() returned after Close() rather than hanging (got %d)", modal_result),
	      modal_result != -1 || !modal_opened);

	Cout() << (ok ? "\nALL CHECKS PASSED\n" : "\nSOME CHECKS FAILED\n");
	SetExitCode(ok ? 0 : 1);
}
