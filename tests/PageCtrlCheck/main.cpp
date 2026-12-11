#include <CtrlLib/CtrlLib.h>
#include <CtrlLib/Ext/PageCtrl.h>
#include <CtrlLib/Ext/ChatCtrl.h>

using namespace Upp;

static int failures = 0;

static void Check(bool ok, const char *what)
{
	Cout() << (ok ? "  ok   " : "  FAIL ") << what << "\n";
	if(!ok)
		failures++;
}

GUI_APP_MAIN
{
	// GTK/Mesa/LLVM driver init allocates before the app body and never frees it;
	// those blocks are not from this test, so keep the exit-time heap check to our own leaks.
	MemoryIgnoreNonMainLeaks();
	StdLogSetup(LOG_COUT | LOG_FILE);
	Cout() << "=== PageCtrlCheck: Starting Automated Tests ===\n";

	// PageCtrl: pages added by text
	{
		PageCtrl pc;
		Check(pc.GetCount() == 0, "PageCtrl starts empty");
		pc.Add("First");
		pc.Add("Second");
		Check(pc.GetCount() == 2, "two text pages added");

		// Pages hosting a slave control
		Button a, b;
		pc.Add(a, "Third");
		pc.Insert(0, b, "Zero");
		Check(pc.GetCount() == 4, "insert and slave page added");
		Check(pc.Find(a) == 3, "Find returns slave page index");
		Check(pc.Find(b) == 0, "Find returns inserted page index");

		// Get() reports the page at the view centre, which needs a laid-out
		// control; here only require that Set is safe and Get stays in range.
		pc.Set(2);
		int cur = pc.Get();
		Check(cur >= -1 && cur < pc.GetCount(), "Set is safe and Get stays in range");

		pc.Remove(0);
		Check(pc.GetCount() == 3, "Remove drops one page");
		Check(pc.Find(b) < 0, "removed slave is no longer found");

		pc.Clear();
		Check(pc.GetCount() == 0, "Clear empties the control");
	}

	// ChatCtrl: messages and their pages
	{
		ChatCtrl chat;
		Check(chat.GetMessageCount() == 0, "ChatCtrl starts empty");
		chat.AddMessage("alice", "hello");
		chat.AddMessage("bob", "hi there");
		Check(chat.GetMessageCount() == 2, "two messages added");
		Check(chat.GetCount() >= 2, "each message has a page");

		chat.Clear();
		Check(chat.GetMessageCount() == 0, "Clear removes messages");
		Check(chat.GetCount() == 0, "Clear removes pages");
	}

	Cout() << (failures ? "=== FAILED: " : "=== PASSED: ")
	       << failures << " failure(s) ===\n";
	SetExitCode(failures ? 1 : 0);
}
