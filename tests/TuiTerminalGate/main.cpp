#include <CtrlLib/CtrlLib.h>
#include <CtrlCore/TuiTerminal.h>

#ifdef PLATFORM_WIN32
#include <windows.h>
#include <io.h>
#endif
#ifdef COMPILER_MSC
#include <crtdbg.h>
#endif

using namespace Upp;

// CtrlCoreTUI 01/02 gate_raw probe. Drives the TuiTerminal seam directly -- no
// cell layer, no widgets, those arrive in later phases.
//
//   TuiTerminalGate            enter raw mode, echo every key as bytes, quit on q
//   TuiTerminalGate --panic    Panic() while raw            (exit path 3)
//   TuiTerminalGate --crash    null dereference while raw   (exit path 5b)
//   TuiTerminalGate --sigint   raise(SIGINT)  (POSIX exit path 4)
//   TuiTerminalGate --sigterm  raise(SIGTERM) (POSIX exit path 4)
//
// What the gate asks: after every one of those the terminal is usable again --
// echo back, cursor visible, normal screen, sane colours.
//
// Everything drawn while raw lives on the alternate screen and is discarded by
// the leave sequence, which is exactly the point of it. So the probe also keeps
// a transcript and prints it to the normal screen afterwards: that is the part
// you can read and paste once the run is over.

class TuiGate : public TopWindow {
public:
	TuiGate() { Title("gate_raw"); }
	// A Ctrl has to exist so Ctrl::Ctrl() runs its ONCELOCK InstallPanicBox():
	// exit path 3 is not armed until then.
};

static bool HasArg(const char *name)
{
	const Vector<String>& a = CommandLine();
	for(int i = 0; i < a.GetCount(); i++)
		if(a[i] == name)
			return true;
	return false;
}

// The panic and crash paths normally end in a modal dialog -- the CRT's
// "abort() has been called" box, or Windows Error Reporting. That is fine when
// a human is watching and fatal when a script is: the box blocks forever with
// no one to click it. --batch turns the dialogs off without touching the exit
// paths themselves, which is what makes these runs automatable.
static void GoBatch()
{
#ifdef PLATFORM_WIN32
	SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
#endif
#ifdef COMPILER_MSC
	_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
	_CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
	_CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
	_CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
	_CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
#endif
}

// Start() returns a plain bool by design -- the seam has no error channel and
// needs none, since the caller's only choice is the legacy backend. But when it
// says no, someone has to be able to find out which precondition failed, so the
// probe re-checks them here rather than guessing.
static void ReportWhyStartFailed()
{
#ifdef PLATFORM_WIN32
	Cout() << "  _isatty(0)=" << (int)_isatty(0) << " _isatty(1)=" << (int)_isatty(1) << "\n";
	HANDLE hin  = GetStdHandle(STD_INPUT_HANDLE);
	HANDLE hout = GetStdHandle(STD_OUTPUT_HANDLE);
	Cout() << "  stdin type=" << (int)GetFileType(hin)
	       << " stdout type=" << (int)GetFileType(hout)
	       << "  (1=disk 2=char 3=pipe)\n";
	DWORD m = 0;
	if(GetConsoleMode(hout, &m))
		Cout() << "  GetConsoleMode(stdout) ok, mode=" << FormatIntHex(m) << "\n";
	else
		Cout() << "  GetConsoleMode(stdout) FAILED, error " << (int)GetLastError() << "\n";
	if(GetConsoleMode(hin, &m))
		Cout() << "  GetConsoleMode(stdin) ok, mode=" << FormatIntHex(m) << "\n";
	else
		Cout() << "  GetConsoleMode(stdin) FAILED, error " << (int)GetLastError() << "\n";
#endif
}

// One input chunk, rendered so control bytes are unambiguous: Ctrl+C has to be
// visible as 03, not as a terminated process.
static String Describe(const String& b)
{
	String hex, txt;
	for(int i = 0; i < b.GetCount(); i++) {
		byte c = b[i];
		if(i) hex << ' ';
		hex << Format("%02x", (int)c);
		if(c == 0x1b)            txt << "<ESC>";
		else if(c == '\r')       txt << "<CR>";
		else if(c == '\n')       txt << "<LF>";
		else if(c == '\t')       txt << "<TAB>";
		else if(c == 0x7f)       txt << "<DEL>";
		else if(c < 0x20)        txt << '^' << (char)(c + '@');
		else if(c < 0x7f)        txt << (char)c;
		else                     txt << '.';
	}
	return hex + "   " + txt;
}

GUI_APP_MAIN
{
	if(HasArg("--batch"))
		GoBatch();

	// Instantiate before Start(): see TuiGate above.
	TuiGate gate;

	TuiTerminal& t = TheTuiTerminal();
	if(!t.Start()) {
		Cout() << "gate_raw: Start() failed -- stdin/stdout is not a console, "
		          "or the console has no VT support. Interactive test skipped.\n";
		ReportWhyStartFailed();
		return;                            // atexit Stop() is a no-op
	}

	const TuiCapabilities& caps = t.GetCapabilities();
	Size sz = t.GetCellSize();

	Vector<String> transcript;
	transcript.Add(Format("cells %d x %d, colors %d, mouse %d, kitty_keys %d, win32_input %d",
	                      sz.cx, sz.cy, caps.colors, (int)caps.mouse,
	                      (int)caps.kitty_keys, (int)caps.win32_input));

	t.Put("\x1b[1;32mgate_raw: raw mode + alternate screen active\x1b[0m\r\n");
	t.Put(transcript[0] + "\r\n");
	t.Put("Type anything -- keys are shown as raw bytes. Ctrl+C must appear as 03,\r\n"
	      "not kill the process. Resize the window to see a size event.\r\n"
	      "\x1b[1mPress q to leave.\x1b[0m\r\n\r\n");
	t.Sync();

	if(HasArg("--panic")) {
		Panic("gate_raw: forced Panic while in raw mode");
		// not reached: the TUI panic box restores the terminal, writes the
		// message to stderr, then Core aborts.
	}

	if(HasArg("--crash")) {
		volatile int *p = NULL;
		*p = 0;                            // exit path 5b
	}

#ifdef PLATFORM_POSIX
	if(HasArg("--sigint"))
		raise(SIGINT);                     // exit path 4
	if(HasArg("--sigterm"))
		raise(SIGTERM);                    // exit path 4
#endif

	String why = "timeout";
	int    t0  = msecs();
	while(msecs(t0) < 120000) {
		if(!t.WaitInput(250))
			continue;
		Size nsz = t.GetCellSize();
		if(nsz != sz) {
			sz = nsz;
			String l = Format("resize -> %d x %d", sz.cx, sz.cy);
			transcript.Add(l);
			t.Put(l + "\r\n");
			t.Sync();
		}
		String b = t.ReadInput();
		if(!b.GetCount())
			continue;
		String l = Describe(b);
		transcript.Add(l);
		t.Put(l + "\r\n");
		t.Sync();
		if(b.Find('q') >= 0) {
			why = "q pressed";
			break;
		}
	}

	t.Stop();                              // explicit here; atexit repeats it as a no-op

	// Normal screen again: this is the evidence the alternate screen threw away.
	Cout() << "gate_raw: left raw mode (" << why << "), "
	       << transcript.GetCount() << " lines:\n";
	for(int i = 0; i < transcript.GetCount(); i++)
		Cout() << "  " << transcript[i] << "\n";
	Cout() << "gate_raw: if this line is echoed normally and the cursor is back, "
	          "restore worked.\n";
}
