#include <CtrlLib/CtrlLib.h>
#include <Manager/Manager.h>
#include "NavModel.h"

static int RunTask80Checks()
{
	String root = GetEnv("MANAGER_TASK80_TEST_ROOT");
	if(root.IsEmpty()) {
		Cerr() << "MANAGER_TASK80_TEST_ROOT is required\n";
		return 1;
	}
	auto check = [](bool ok, const char *what) {
		if(!ok) Cerr() << "FAIL: " << what << "\n";
		return ok;
	};
	ManagerStore store;
	store.SetRootDir(root);
	Project project;
	project.slug = "task80/repo";
	project.org = "task80";
	project.title = "repo";
	project.status = "open";
	if(!check(store.SaveProject(project), "save fixture project")) return 1;
	Phase phase;
	phase.seq = 1;
	phase.project = project.slug;
	phase.title = "phase";
	phase.slug = "phase";
	phase.status = "open";
	if(!check(store.SavePhase(phase), "save fixture phase")) return 1;
	if(!check(store.LoadAll(), "load fixture store")) return 1;

	Vector<String> values;
	values << "agent-doable" << "human-operator-required" << "human-only";
	for(const String& value : values) {
		Vector<String> add;
		add << project.slug << "1" << ("task " + value) << "participation" << value;
		if(!check(CmdAddTask(store, add) == 0, "CLI create accepts each participation value")) return 1;
		if(!check(store.LoadAll(), "reload each created task")) return 1;
	}
	Vector<String> invalid_add;
	invalid_add << project.slug << "1" << "invalid" << "participation" << "sometimes";
	int next_before = store.NextTaskSeq(project.slug);
	if(!check(CmdAddTask(store, invalid_add) != 0 && store.NextTaskSeq(project.slug) == next_before,
	          "CLI create rejects invalid participation without creating a task")) return 1;
	if(!check(store.LoadAll(), "reload created tasks")) return 1;
	for(int i = 0; i < values.GetCount(); i++) {
		const Task *task = store.FindTask(project.slug, i + 1);
		if(!check(task && task->participation == values[i], "JSON roundtrip preserves participation")) return 1;
	}

	String legacy_json = "{\"seq\":4,\"project\":\"task80/repo\",\"phase_seq\":1,\"title\":\"legacy\",\"description\":\"\",\"details\":\"\",\"instructions\":\"\",\"result\":\"\",\"status\":\"open\",\"link_next_task\":0,\"urgency\":0,\"urgency_note\":\"\",\"slug\":\"legacy\"}";
	String legacy_path = AppendFileName(store.TasksDir(project.slug), ManagerStore::FileNameFor(4, "legacy"));
	if(!check(SaveFile(legacy_path, legacy_json), "write legacy task JSON")) return 1;
	if(!check(store.LoadAll(), "load legacy task JSON")) return 1;
	const Task *legacy = store.FindTask(project.slug, 4);
	if(!check(legacy && legacy->participation == "agent-doable", "legacy JSON defaults to agent-doable")) return 1;
	Task migrated = *legacy;
	if(!check(store.SaveTask(migrated), "persist legacy compatibility default")) return 1;
	if(!check(LoadFile(legacy_path).Find("\"participation\": \"agent-doable\"") >= 0,
	          "saved legacy JSON contains compatibility default")) return 1;
	if(!check(store.LoadAll(), "reload migrated legacy task")) return 1;
	legacy = store.FindTask(project.slug, 4);
	if(!check(legacy && legacy->participation == "agent-doable", "migrated value survives reload")) return 1;

	ManagerNav nav(store);
	NavNode node;
	node.kind = NavNode::TASK;
	node.slug = project.slug;
	node.seq = 1;
	for(const String& value : values) {
		if(!check(nav.SetTaskParticipation(node, value), "ManagerApp NavModel edits participation")) return 1;
		if(!check(store.LoadAll(), "reload ManagerApp edit")) return 1;
		const Task *task = store.FindTask(project.slug, 1);
		if(!check(task && task->participation == value, "ManagerApp edit persists")) return 1;
		String detail = nav.Detail(node);
		if(!check(detail.Find("Human participation: " + value) >= 0, "ManagerApp detail displays participation")) return 1;
	}
	if(!check(!nav.SetTaskParticipation(node, "sometimes"), "ManagerApp rejects invalid value")) return 1;
	Cout() << "PASS: Task80 values, validation, legacy default/migration, JSON roundtrip and GUI/TUI NavModel persistence\n";
	return 0;
}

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
		list.AddColumn("Info", 22);   // human-input view: creation time
		list.AddColumn("Links", 6);   // human-input view only
		Add(pathLbl.HSizePos(2, 2).TopPos(0, 24));
		Add(list.HSizePos(0, 0).VSizePos(26, 0));
	}
};

// Right pane: the first line is a heading (bold, underlined, highlight colour);
// the rest is body text. Both are top-left aligned, because Label centres both
// axes by default (AlignCenter/AlignVCenter).
class DetailPane : public ParentCtrl {
public:
	Label head;
	Label body;

	DetailPane()
	{
		head.SetFont(StdFont().Bold().Underline());
		head.SetInk(SColorHighlight());
		head.AlignLeft().AlignTop();
		body.AlignLeft().AlignTop();
		Add(head.HSizePos(6, 6).TopPos(4, 24));
		Add(body.HSizePos(6, 6).VSizePos(32, 6));
	}

	void SetText(const String& text)
	{
		int nl = text.Find('\n');
		head.SetLabel(nl < 0 ? text : text.Left(nl));
		body.SetLabel(nl < 0 ? String() : text.Mid(nl + 1));
	}
};

class ManagerAppWindow : public TopWindow {
	MenuBar    menu;
	StatusBar  status;
	NavPane    left;
	DetailPane detail;
	Splitter   splitter;
	ManagerStore store;
	ManagerNav   nav;
	Vector<NavNode> rows;   // rows[0] is ".." when not at the root
	bool rebuilding = false;
	String root_status;
	bool human_mode = false;      // F3: read-only list of human-input records
	Vector<String> human_ids;     // ids shown in human mode, in list order

public:
	ManagerAppWindow() : nav(store)
	{
		Title("Manager");
		SetRect(0, 0, 900, 540);
		Sizeable().Zoomable();

		LoadStore();

		// Frames first, as in examples/TUI/TuiCommander: the menu is attached before it is filled.
		AddFrame(menu);
		AddFrame(status);

		menu.Set([=](Bar& bar) {
			bar.Sub("File", [=](Bar& b) {
				b.Add("Reload\tCtrl+R", [=] { Reload(); }).Key(K_CTRL_R);
				b.Add("Exit\tCtrl+Q", [=] { Break(); }).Key(K_CTRL_Q);
			});
			bar.Sub("View", [=](Bar& b) {
				b.Add("Human input (read-only)\tF3", [=] { ToggleHuman(); }).Key(K_F3);
			});
			bar.Sub("Task", [=](Bar& b) {
				NavNode target;
				bool valid = Selected(target);
				b.Add("Status: open",        [=] { QuickStatus(target, valid, "open"); });
				b.Add("Status: in-progress", [=] { QuickStatus(target, valid, "in-progress"); });
				b.Add("Status: done",        [=] { QuickStatus(target, valid, "done"); });
				b.Add("Edit result...",      [=] { EditTaskResult(target, valid); });
				b.Add("Participation: agent-doable", [=] { QuickTaskParticipation(target, valid, "agent-doable"); });
				b.Add("Participation: human-operator-required", [=] { QuickTaskParticipation(target, valid, "human-operator-required"); });
				b.Add("Participation: human-only", [=] { QuickTaskParticipation(target, valid, "human-only"); });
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

		// WhenSel fires on every cursor change (keyboard and mouse), so R follows L.
		// It can run before ArrayCtrl stores the new cursor, so the refresh is posted
		// and reads the cursor after the current event has finished.
		left.list.WhenSel        = [=] { if(!rebuilding) PostCallback([=] { ShowDetail(); }); };
		left.list.WhenLeftClick  = [=] { ShowDetail(); };

		splitter.Horz(left, detail);
		Add(splitter.SizePos());

		Refresh(0);
		ReportStatus();
	}

	bool LoadStore()
	{
		String root;
		bool has_configured_root = false;
		if(!ManagerLoadRoot(root, has_configured_root)) {
			root_status = "Manager configuration could not be loaded; see console output";
			return false;
		}
		store.SetRootDir(root);
		if(!store.LoadAll()) {
			root_status = "Could not load Manager projects from " + root;
			return false;
		}
		root_status = has_configured_root ? String() :
			"Manager root not configured; using " + root + " (set with: Manager config set root <dir>)";
		return true;
	}

	void ReportStatus()
	{
		if(!root_status.IsEmpty()) {
			status.Set(root_status);
			return;
		}
		if(store.Projects().IsEmpty())
			status.Set("No Manager projects found in " + store.RootDir() + " (set the root with: Manager config set root <dir>)");
	}

	// Rebuilds the list for the current location and keeps the cursor when possible.
	void Refresh(int keep_cursor)
	{
		rebuilding = true;
		rows.Clear();
		left.list.Clear();
		if(human_mode) {
			FillHumanList();
			if(!human_ids.IsEmpty())
				left.list.SetCursor(min(keep_cursor, human_ids.GetCount() - 1));
			rebuilding = false;
			left.list.SetFocus();
			ShowDetail();
			return;
		}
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
		// Rebuilding the list can leave keyboard focus elsewhere; keep arrows working on L.
		left.list.SetFocus();
		ShowDetail();
	}

	// F3 switches L/R between the project tree and the read-only human-input list.
	void ToggleHuman()
	{
		human_mode = !human_mode;
		human_ids.Clear();
		if(human_mode) {
			human_ids = ManagerHumanIds(store);
			status.Set("Human input (read-only): F3 returns to projects");
		}
		else
			status.Set(String());
		Refresh(0);
	}

	// One row per record: id and first line, creation time, number of links.
	void FillHumanList()
	{
		left.pathLbl.SetLabel(Format("Human input: %d records (read-only)", human_ids.GetCount()));
		for(const String& id : human_ids) {
			ManagerHumanRecord r;
			if(!ManagerHumanLoad(store, id, r)) {
				left.list.Add(id + "  (unreadable)", String(), String());
				continue;
			}
			int nl = r.text.Find('\n');
			String first = nl < 0 ? r.text : r.text.Left(nl);
			first.Replace("\t", "    ");
			left.list.Add(id + "  " + first, r.created, AsString(r.links.GetCount()));
		}
	}

	// The record is shown verbatim in R. The heading is the id and creation time,
	// so the first line of R's body is the record's own text, unchanged.
	String HumanDetailText(const String& id)
	{
		ManagerHumanRecord r;
		if(!ManagerHumanLoad(store, id, r))
			return id + "\nThis record could not be read.";
		String t = r.id + "  " + r.created + "\n" + r.text;
		t << "\n\nLinks:";
		if(r.links.IsEmpty())
			t << " none";
		for(const ManagerHumanLink& l : r.links)
			t << "\n  " << l.kind << ": " << l.ref;
		return t;
	}

	bool Selected(NavNode& n)
	{
		if(human_mode)
			return false;   // quick actions never apply to human-input records
		int c = left.list.GetCursor();
		if(c < 0 || c >= rows.GetCount() || rows[c].kind == NavNode::UP)
			return false;
		n = rows[c];
		return true;
	}

	void ShowDetail()
	{
		if(human_mode) {
			int c = left.list.GetCursor();
			detail.SetText(c >= 0 && c < human_ids.GetCount() ? HumanDetailText(human_ids[c]) : String());
			return;
		}
		NavNode n;
		detail.SetText(Selected(n) ? nav.Detail(n) : String());
	}

	void ActivateSelected()
	{
		if(human_mode) {
			ShowDetail();   // records have no children; Enter just refreshes R
			return;
		}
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
		bool loaded = LoadStore();
		if(human_mode)
			human_ids = ManagerHumanIds(store);
		Refresh(left.list.GetCursor());
		if(loaded)
			status.Set("Reloaded");
		ReportStatus();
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

	void QuickTaskParticipation(const NavNode& target, bool valid, const String& value)
	{
		Done(target, valid && nav.SetTaskParticipation(target, value), "task participation");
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
			if(human_mode)
				return true;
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
	if(GetEnv("MANAGERAPP_TASK80_TEST") == "1") {
		SetExitCode(RunTask80Checks());
		return;
	}
	ManagerAppWindow win;
	win.Run();
}
