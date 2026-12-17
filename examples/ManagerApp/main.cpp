#include <CtrlLib/CtrlLib.h>
#include <Manager/Manager.h>
#include "NavModel.h"

// Same code for the GUI and the GUI TUI mainconfigs.
// Enter opens a container, Backspace goes up, Escape quits.

// Left pane: breadcrumb above the folder-style list.
class NavPane : public ParentCtrl {
public:
	Label     pathLbl;
	ArrayCtrl list;

	NavPane()
	{
		pathLbl.SetFont(StdFont().Bold());
		list.AddColumn("Name", 36);
		list.AddColumn("Info", 20);
		Add(pathLbl.HSizePos(2, 2).TopPos(0, 24));
		Add(list.HSizePos(0, 0).VSizePos(26, 0));
	}
};

class ManagerAppWindow : public TopWindow {
	MenuBar    menu;
	StatusBar  status;
	NavPane    left;
	Label      detail;
	Splitter   splitter;
	ManagerStore store;
	ManagerNav   nav;
	Vector<NavNode> rows;   // rows[0] is ".." when not at the root
	bool rebuilding = false;

public:
	ManagerAppWindow() : nav(store)
	{
		Title("Manager");
		SetRect(0, 0, 900, 540);
		Sizeable().Zoomable();

		String root;
		if(ManagerLoadRoot(root)) {
			store.SetRootDir(root);
			store.LoadAll();
		}

		// Frames first, as in examples/TUI/TuiCommander: the menu is attached before it is filled.
		AddFrame(menu);
		AddFrame(status);

		menu.Set([=](Bar& bar) {
			bar.Sub("File", [=](Bar& b) {
				b.Add("Reload\tCtrl+R", [=] { Reload(); }).Key(K_CTRL_R);
				b.Add("Exit\tCtrl+Q", [=] { Break(); }).Key(K_CTRL_Q);
			});
			bar.Sub("Task", [=](Bar& b) {
				NavNode target;
				bool valid = Selected(target);
				b.Add("Status: open",        [=] { QuickStatus(target, valid, "open"); });
				b.Add("Status: in-progress", [=] { QuickStatus(target, valid, "in-progress"); });
				b.Add("Status: done",        [=] { QuickStatus(target, valid, "done"); });
				b.Add("Edit result...",      [=] { EditTaskResult(target, valid); });
				for(int v = 1; v <= 5; v++)
					b.Add(Format("Urgency: %d", v), [=] { QuickTaskUrgency(target, valid, v); });
			});
			bar.Sub("Package", [=](Bar& b) {
				NavNode target;
				bool valid = Selected(target);
				b.Add("Status: open",        [=] { QuickPackageStatus(target, valid, "open"); });
				b.Add("Status: in-progress", [=] { QuickPackageStatus(target, valid, "in-progress"); });
				b.Add("Status: done",        [=] { QuickPackageStatus(target, valid, "done"); });
				for(int v = 1; v <= 5; v++) {
					b.Add(Format("Urgency: %d", v),  [=] { QuickPackage(target, valid, false, v); });
					b.Add(Format("Strategy: %d", v), [=] { QuickPackage(target, valid, true, v); });
				}
			});
			bar.Sub("Project", [=](Bar& b) {
				NavNode target;
				bool valid = Selected(target);
				for(int v = 1; v <= 5; v++)
					b.Add(Format("Strategy: %d", v), [=] { QuickProjectStrategy(target, valid, v); });
			});
		});

		left.list.WhenLeftClick  = [=] { ShowDetail(); };

		splitter.Horz(left, detail);
		Add(splitter.SizePos());

		Refresh(0);
		ReportIfEmpty();
	}

	// An empty list is silent otherwise; say where the store looked.
	void ReportIfEmpty()
	{
		if(store.Projects().IsEmpty())
			status.Set("No Manager projects found in " + store.RootDir() + " (set the root with: Manager config set root <dir>)");
	}

	// Rebuilds the list for the current location and keeps the cursor when possible.
	void Refresh(int keep_cursor)
	{
		rebuilding = true;
		rows.Clear();
		left.list.Clear();
		if(!nav.AtRoot()) {
			NavNode up;
			up.kind = NavNode::UP;
			up.label = "..";
			rows.Add(pick(up));
		}
		Vector<NavNode> children = nav.Children();
		for(NavNode& n : children)
			rows.Add(pick(n));
		for(const NavNode& n : rows)
			left.list.Add(n.label, n.info);
		if(!rows.IsEmpty())
			left.list.SetCursor(min(keep_cursor, rows.GetCount() - 1));
		left.pathLbl.SetLabel(nav.PathText());
		rebuilding = false;
		ShowDetail();
	}

	bool Selected(NavNode& n)
	{
		int c = left.list.GetCursor();
		if(c < 0 || c >= rows.GetCount() || rows[c].kind == NavNode::UP)
			return false;
		n = rows[c];
		return true;
	}

	void ShowDetail()
	{
		NavNode n;
		detail.SetLabel(Selected(n) ? nav.Detail(n) : String());
	}

	void ActivateSelected()
	{
		int c = left.list.GetCursor();
		if(c < 0 || c >= rows.GetCount())
			return;
		NavNode n = rows[c];
		if(n.kind == NavNode::UP) {
			nav.Up();
			Refresh(0);
			return;
		}
		if(nav.Enter(n))
			Refresh(1); // Select the first child, skipping the leading ".." row.
		else
			ShowDetail();
	}

	void Reload()
	{
		String root;
		if(ManagerLoadRoot(root)) {
			store.SetRootDir(root);
			store.LoadAll();
		}
		Refresh(left.list.GetCursor());
		status.Set("Reloaded");
		ReportIfEmpty();
	}

	void Done(const NavNode& target, bool ok, const char* what)
	{
		status.Set(ok ? Format("%s: saved", what) : Format("%s: not applicable here", what));
		Refresh(left.list.GetCursor());
		for(int i = 0; i < rows.GetCount(); i++)
			if(rows[i].kind == target.kind && rows[i].slug == target.slug &&
			   rows[i].seq == target.seq && rows[i].title == target.title) {
				left.list.SetCursor(i);
				ShowDetail();
				break;
			}
	}

	void QuickStatus(const NavNode& target, bool valid, const String& s)
	{
		Done(target, valid && nav.SetTaskStatus(target, s), "status");
	}

	void QuickTaskUrgency(const NavNode& target, bool valid, int v)
	{
		Done(target, valid && nav.SetTaskUrgency(target, v), "task urgency");
	}

	void EditTaskResult(const NavNode& target, bool valid)
	{
		if(!valid || target.kind != NavNode::TASK) {
			Done(target, false, "task result");
			return;
		}
		const Task* task = store.FindTask(target.slug, target.seq);
		if(!task) {
			Done(target, false, "task result");
			return;
		}
		String result = task->result;
		if(!EditText(result, "Edit task result", "Result"))
			return;
		Done(target, nav.SetTaskResult(target, result), "task result");
	}

	void QuickPackage(const NavNode& target, bool valid, bool strategy, int v)
	{
		Done(target, valid && nav.SetPackageScale(target, strategy, v), strategy ? "package strategy" : "package urgency");
	}

	void QuickPackageStatus(const NavNode& target, bool valid, const String& s)
	{
		Done(target, valid && nav.SetPackageStatus(target, s), "package status");
	}

	void QuickProjectStrategy(const NavNode& target, bool valid, int v)
	{
		Done(target, valid && target.kind == NavNode::REPO && nav.SetProjectStrategy(target.slug, v), "project strategy");
	}

	bool Key(dword key, int count) override
	{
		if(key == K_ENTER) {
			ActivateSelected();
			return true;
		}
		if(key == K_BACKSPACE) {
			nav.Up();
			Refresh(0);
			return true;
		}
		if(key == K_ESCAPE) {
			Break();
			return true;
		}
		return TopWindow::Key(key, count);
	}
};

GUI_APP_MAIN
{
	ManagerAppWindow win;
	win.Run();
}
