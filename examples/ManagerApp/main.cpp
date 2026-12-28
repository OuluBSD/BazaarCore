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
//
// Record bodies edit IN THIS PANE, never in a nested Execute() modal: the TUI
// backend paints TextCtrl-family controls invisibly inside Execute() modals
// (verified 2026-12-24 in SweAgentTui), while this pane runs under the app's
// own Run() loop where DocEdit renders fine.
class DetailPane : public ParentCtrl {
public:
	Label    head;
	Label    body;
	DocEdit  editor;
	Label    editHint;
	bool     editing = false;

	DetailPane()
	{
		head.SetFont(StdFont().Bold().Underline());
		head.SetInk(SColorHighlight());
		head.AlignLeft().AlignTop();
		body.AlignLeft().AlignTop();
		editor.Hide();
		editHint.SetLabel("Ctrl+S saves · Esc cancels");
		editHint.Hide();
		Add(head.HSizePos(6, 6).TopPos(4, 24));
		Add(body.HSizePos(6, 6).VSizePos(32, 6));
		Add(editor.HSizePos(6, 6).VSizePos(32, 26));
		Add(editHint.BottomPos(4, 20).HSizePos(6, 6));
	}

	void BeginEdit(const String& text, const String& hint)
	{
		editing = true;
		body.Hide();
		editor.Set(text);
		editHint.SetLabel(hint);
		editor.Show();
		editHint.Show();
		editor.SetFocus();
	}

	void EndEdit()
	{
		editing = false;
		editor.Hide();
		editHint.Hide();
		body.Show();
	}

	bool IsEditing() const { return editing; }

	String EditedText() const { return editor.Get(); }

	void SetText(const String& text)
	{
		int nl = text.Find('\n');
		head.SetLabel(nl < 0 ? text : text.Left(nl));
		body.SetLabel(nl < 0 ? String() : text.Mid(nl + 1));
	}
};

// Protection management: interval plus questionnaire rows ("empty rows are
// ignored", so clearing a row removes that question). EditString-only -- the
// EditField family renders inside Execute() modals under the TUI backend.
// Ctrl handles are not UPP container guests, so the rows live in a fixed
// capacity array rather than a Vector.
class ProtectDlg : public TopWindow {
	enum { MaxQuestions = 8 };
public:
	EditString          intervalEd;
	Label               qLabels[MaxQuestions];
	EditString          qEdits[MaxQuestions];
	EditString          aEdits[MaxQuestions];
	Button              ok, cancel;
	int                 rowCount = 0;

	explicit ProtectDlg(const MemoryRecord& rec)
	{
		int nq = min(rec.policy.questions.GetCount(), MaxQuestions - 1);
		rowCount = nq + 1; // one blank row accepts a new question
		SetRect(0, 0, 640, 120 + rowCount * 58);
		Title("Protect memory");
		int y = 8;
		Label intro;
		intro.SetLabel(Format("Interval between edits (seconds; 0 = none): currently %d%s",
		                      rec.policy.interval_secs,
		                      rec.policy.questions.GetCount() >= MaxQuestions
		                      ? "  (only the first questions fit here; use the mgr CLI for the rest)"
		                      : String()));
		Add(intro.HSizePos(8, 8).TopPos(y, 20));
		y += 24;
		String cur = AsString(rec.policy.interval_secs);
		intervalEd <<= cur.ToWString();
		Add(intervalEd.HSizePos(8, 8).TopPos(y, 26));
		y += 34;
		for(int i = 0; i < rowCount; i++) {
			qLabels[i].SetLabel(i < nq
			       ? Format("Question %d (clear both fields to remove):", i + 1)
			       : Format("New question %d (blank rows are ignored):", i + 1));
			Add(qLabels[i].HSizePos(8, 8).TopPos(y, 18));
			y += 20;
			if(i < nq) {
				qEdits[i] <<= rec.policy.questions[i].question.ToWString();
				aEdits[i] <<= rec.policy.questions[i].answer.ToWString();
			}
			Add(qEdits[i].HSizePos(8, 328).TopPos(y, 26));
			Add(aEdits[i].HSizePos(336, 8).TopPos(y, 26));
			y += 32;
		}
		ok.SetLabel("Save");
		cancel.SetLabel("Cancel");
		Acceptor(ok, IDOK);
		Rejector(cancel, IDCANCEL);
		Add(ok.RightPos(80, 72).BottomPos(8, 26));
		Add(cancel.RightPos(8, 72).BottomPos(8, 26));
	}

	// Raw field values; the window validates and applies them.
	String GetInterval()   { return ~intervalEd; }
	String GetQuestion(int i) { return ~qEdits[i]; }
	String GetAnswer(int i)   { return ~aEdits[i]; }
	int    RowCount() const { return rowCount; }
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
	// In-window memory record editing (never a nested Execute() modal -- the TUI
	// backend paints TextCtrl-family controls invisibly there; see DetailPane).
	String           mem_edit_slug, mem_edit_name;
	Vector<String>   mem_edit_answers;
	bool             search_mode = false;   // F4: rows are scoped search hits
	Vector<NavNode>  search_rows;           // synthesized MEMORY_RECORD rows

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
			bar.Sub("Memory", [=](Bar& b) {
				NavNode target;
				bool valid = Selected(target);
				bool record = valid && target.kind == NavNode::MEMORY_RECORD;
				b.Add("Add record...",         [=] { AddMemoryFlow(); });
				b.Add("Search in scope...\tF4", [=] { SearchKeyToggle(); });
				b.Add("Find / replace all...", [=] { ReplaceFlow(); });
				if(record) {
					b.Add("Edit text...\tF2", [=] { MemoryEditFlow(target.slug, target.title); });
					b.Add("Set topics...",    [=] { MemoryTopicsFlow(target.slug, target.title); });
					b.Add("Delete record",    [=] { MemoryDeleteFlow(target.slug, target.title); });
					b.Add("Protect...",       [=] { MemoryProtectFlow(target.slug, target.title); });
					b.Add("Unprotect",        [=] { MemoryUnprotectFlow(target.slug, target.title); });
				}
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
		store.ApplyConfigBindings();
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
			if(!detail.IsEditing())
				left.list.SetFocus();
			ShowDetail();
			return;
		}
		if(search_mode) {
			for(const NavNode& n : search_rows)
				rows.Add(pick(n));
			for(const NavNode& n : rows)
				left.list.Add(n.label, n.info);
			left.pathLbl.SetLabel("Search results");
			if(!rows.IsEmpty())
				left.list.SetCursor(min(keep_cursor, rows.GetCount() - 1));
			rebuilding = false;
			if(!detail.IsEditing())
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
		if(!detail.IsEditing())
			left.list.SetFocus();
		ShowDetail();
	}

	// F3 switches L/R between the project tree and the read-only human-input list.
	void ToggleHuman()
	{
		if(search_mode) {
			status.Set("Leave memory search first (F4)");
			return;
		}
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
		if(detail.IsEditing())
			return;   // the pane belongs to the editor until save/cancel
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

	// ---- Memory (Seppo, 2026-12-25: the human antidote tool side of the
	// guarded store. Every write goes through the library guards; deletes stay
	// unguarded so a poisoned clause can always be erased.) ----

	void MemStatus(bool ok, const String& what, const String& error)
	{
		status.Set(ok ? what + ": saved" : (error.IsEmpty() ? what + ": failed" : what + ": " + error));
	}

	void RefreshAfterMem(const NavNode& target, bool ok, const String& what, const String& error)
	{
		MemStatus(ok, what, error);
		Refresh(left.list.GetCursor());
		for(int i = 0; i < rows.GetCount(); i++)
			if(rows[i].kind == target.kind && rows[i].slug == target.slug &&
			   rows[i].seq == target.seq && rows[i].title == target.title) {
				left.list.SetCursor(i);
				break;
			}
		ShowDetail();
	}

	bool AskGuardAnswers(const MemoryRecord& rec, Vector<String>& out)
	{
		out.Clear();
		int n = rec.policy.questions.GetCount();
		for(int i = 0; i < n; i++) {
			String a;
			if(!EditText(a, Format("Protected memory (%d of %d)", i + 1, n),
			           rec.policy.questions[i].question))
				return false;   // cancelled
			out.Add(a);
		}
		return true;
	}

	void BeginMemEdit(const String& slug, const String& name, const MemoryRecord& rec)
	{
		int now = MemoryNowEpoch();
		String warn;
		if(rec.policy.penalty_until > now)
			warn = Format("Penalty window active: %d s left -- edits are refused until it lapses.",
			              rec.policy.penalty_until - now);
		else if(rec.policy.interval_secs > 0 && rec.modified > 0 &&
		        now - rec.modified < rec.policy.interval_secs)
			warn = Format("Minimum edit interval active: %d s left.",
			              rec.policy.interval_secs - (now - rec.modified));
		if(!warn.IsEmpty() && PromptOKCancel(warn + "\n\nOpen the editor anyway?") != 1)
			return;
		if(!rec.policy.questions.IsEmpty() && !AskGuardAnswers(rec, mem_edit_answers))
			return;
		mem_edit_slug = slug;
		mem_edit_name = name;
		detail.BeginEdit(rec.text, Format("editing '%s' -- Ctrl+S saves · Esc cancels", name));
	}

	void MemoryEditFlow(const String& slug, const String& name)
	{
		String dir = nav.MemoryDirForSlug(slug);
		MemoryRecord rec;
		if(dir.IsEmpty() || !MemoryGet(dir, name, rec)) {
			ErrorOK("Record could not be read: " + name);
			return;
		}
		BeginMemEdit(slug, name, rec);
	}

	void SaveMemEdit()
	{
		String error;
		bool ok = nav.EditMemoryRecord(nav.MemoryDirForSlug(mem_edit_slug), mem_edit_name,
		                               detail.EditedText(), mem_edit_answers, error);
		if(!ok) {
			ErrorOK(error);   // stay in the editor; wrong answers carry a penalty
			return;
		}
		detail.EndEdit();
		NavNode target;
		target.kind = NavNode::MEMORY_RECORD;
		target.slug = mem_edit_slug;
		target.title = mem_edit_name;
		RefreshAfterMem(target, true, "edit '" + mem_edit_name + "'", String());
	}

	void CancelMemEdit()
	{
		detail.EndEdit();
		status.Set("edit canceled");
		ShowDetail();
	}

	// Comma-separated list -> trimmed, non-empty entries ("a, b ,,c" -> a,b,c).
	static Vector<String> SplitTopics(const String& text)
	{
		Vector<String> topics;
		int start = 0;
		for(int i = 0; i <= text.GetCount(); i++) {
			if(i < text.GetCount() && text[i] != ',')
				continue;
			String t = TrimBoth(text.Mid(start, i - start));
			if(!t.IsEmpty())
				topics.Add(t);
			start = i + 1;
		}
		return topics;
	}

	void AddMemoryFlow()
	{
		String dir = nav.CurrentMemoryDir();
		if(dir.IsEmpty()) {
			PromptOK("Open a Memory or Personal memory section first.");
			return;
		}
		String name;
		if(!EditText(name, "Add memory record", "Record name"))
			return;
		name = TrimBoth(name);
		if(name.IsEmpty()) {
			ErrorOK("Empty record name.");
			return;
		}
		String topics_txt;
		if(!EditText(topics_txt, "Add memory record", "Topics (comma separated, blank = none)"))
			return;
		String error;
		if(!nav.AddMemoryRecord(dir, name, String(), SplitTopics(topics_txt), error)) {
			ErrorOK(error);
			return;
		}
		Refresh(0);
		MemoryRecord rec;
		if(MemoryGet(dir, name, rec))
			BeginMemEdit(nav.CurrentMemorySlug(), name, rec);
	}

	void MemoryTopicsFlow(const String& slug, const String& name)
	{
		String dir = nav.MemoryDirForSlug(slug);
		MemoryRecord rec;
		if(dir.IsEmpty() || !MemoryGet(dir, name, rec)) {
			ErrorOK("Record could not be read: " + name);
			return;
		}
		Vector<String> answers;
		if(!rec.policy.questions.IsEmpty() && !AskGuardAnswers(rec, answers))
			return;   // replacing the topic list is itself a guarded edit
		String joined = rec.topics.IsEmpty() ? String("(none)") : Join(rec.topics, ", ");
		String topics_txt;
		if(!EditText(topics_txt, Format("Set topics ('%s')", name),
		           Format("Now: %s -- enter comma separated topics; blank clears", joined)))
			return;
		String error;
		bool ok = nav.SetMemoryTopics(dir, name, SplitTopics(topics_txt), answers, error);
		NavNode target;
		target.kind = NavNode::MEMORY_RECORD;
		target.slug = slug;
		target.title = name;
		RefreshAfterMem(target, ok, "topics of '" + name + "'", error);
	}

	void MemoryDeleteFlow(const String& slug, const String& name)
	{
		String dir = nav.MemoryDirForSlug(slug);
		if(dir.IsEmpty())
			return;
		if(PromptOKCancel("'" + name + "' will be erased from the working tree. Guards never "
		                  "block deletion; git history keeps whatever was committed.\n\nDelete?") != 1)
			return;
		bool ok = nav.DeleteMemoryRecord(dir, name);
		MemStatus(ok, "delete '" + name + "'", ok ? String() : "delete failed");
		Refresh(left.list.GetCursor());
		ShowDetail();
	}

	void MemoryProtectFlow(const String& slug, const String& name)
	{
		String dir = nav.MemoryDirForSlug(slug);
		MemoryRecord rec;
		if(dir.IsEmpty() || !MemoryGet(dir, name, rec)) {
			ErrorOK("Record could not be read: " + name);
			return;
		}
		if(rec.policy.questions.GetCount() >= 8) {
			ErrorOK("This dialog manages at most 7 questions; use the mgr CLI for more.");
			return;
		}
		Vector<String> answers;
		if(!rec.policy.questions.IsEmpty() && !AskGuardAnswers(rec, answers))
			return;   // changing protection is itself a guarded edit
		ProtectDlg dlg(rec);
		if(dlg.Execute() != IDOK)
			return;
		String interval_txt = TrimBoth(dlg.GetInterval());
		int interval = 0;
		bool digits = !interval_txt.IsEmpty();
		for(int i = 0; i < interval_txt.GetCount(); i++)
			if(interval_txt[i] < '0' || interval_txt[i] > '9')
				digits = false;
		if(!digits) {
			ErrorOK("Interval must be a non-negative integer of seconds.");
			return;
		}
		interval = ScanInt(interval_txt);
		Vector<MemoryQuestion> questions;
		for(int i = 0; i < dlg.RowCount(); i++) {
			String q = TrimBoth(dlg.GetQuestion(i));
			String a = TrimBoth(dlg.GetAnswer(i));
			if(q.IsEmpty() && a.IsEmpty())
				continue;                       // blank row: ignored / removal
			if(q.IsEmpty() || a.IsEmpty()) {
				ErrorOK(Format("Question %d needs both a question and an answer (or both fields empty).", i + 1));
				return;
			}
			MemoryQuestion question;
			question.question = q;
			question.answer = a;
			questions.Add(question);
		}
		String error;
		bool ok = nav.ProtectMemoryRecord(dir, name, interval, questions, false, answers, error);
		NavNode target;
		target.kind = NavNode::MEMORY_RECORD;
		target.slug = slug;
		target.title = name;
		RefreshAfterMem(target, ok, "protect '" + name + "'", error);
	}

	void MemoryUnprotectFlow(const String& slug, const String& name)
	{
		String dir = nav.MemoryDirForSlug(slug);
		MemoryRecord rec;
		if(dir.IsEmpty() || !MemoryGet(dir, name, rec)) {
			ErrorOK("Record could not be read: " + name);
			return;
		}
		if(PromptOKCancel("Remove every guard from '" + name + "'?\n\n"
		                  "Unprotecting is itself a guarded edit.") != 1)
			return;
		Vector<String> answers;
		if(!rec.policy.questions.IsEmpty() && !AskGuardAnswers(rec, answers))
			return;
		String error;
		bool ok = nav.ProtectMemoryRecord(dir, name, 0, Vector<MemoryQuestion>(), true, answers, error);
		NavNode target;
		target.kind = NavNode::MEMORY_RECORD;
		target.slug = slug;
		target.title = name;
		RefreshAfterMem(target, ok, "unprotect '" + name + "'", error);
	}

	void SearchKeyToggle()
	{
		if(search_mode) {
			search_mode = false;
			search_rows.Clear();
			status.Set(String());
			Refresh(0);
			return;
		}
		String dir = nav.CurrentMemoryDir();
		if(dir.IsEmpty()) {
			PromptOK("Open a Memory or Personal memory section first.");
			return;
		}
		String query;
		if(!EditText(query, "Search memory", "Query"))
			return;
		query = TrimBoth(query);
		if(query.IsEmpty())
			return;
		String topic;
		EditText(topic, "Search memory", "Topic filter (blank = any)");
		Vector<MemoryHit> hits = nav.SearchMemory(dir, query, TrimBoth(topic));
		String slug = nav.CurrentMemorySlug();
		search_rows.Clear();
		for(const MemoryHit& hit : hits) {
			NavNode n;
			n.kind = NavNode::MEMORY_RECORD;
			n.slug = slug;
			n.title = hit.name;
			n.label = hit.name;
			n.info = Format("score %d", hit.score);
			search_rows.Add(pick(n));
		}
		search_mode = true;
		status.Set(Format("'%s': %d hit(s) -- F4 restores the full list", query,
		                  search_rows.GetCount()));
		Refresh(0);
	}

	void ReplaceFlow()
	{
		String dir = nav.CurrentMemoryDir();
		if(dir.IsEmpty()) {
			PromptOK("Open a Memory or Personal memory section first.");
			return;
		}
		String find, replace;
		if(!EditText(find, "Find / replace all", "Find"))
			return;
		if(!EditText(replace, "Find / replace all", "Replace with"))
			return;
		MemoryReplaceResult plan = nav.ReplaceMemoryAll(dir, find, replace, false, Vector<String>());
		if(!plan.ok) {
			ErrorOK(plan.error);
			return;
		}
		if(plan.changes.IsEmpty()) {
			PromptOK("Nothing to replace.");
			return;
		}
		String msg = "Planned changes:";
		for(const String& line : plan.changes)
			msg << "\n  " << line;
		msg << "\n\nProtected records stop the run unless their questions are answered elsewhere.\n\nApply now?";
		if(PromptOKCancel(msg) != 1)
			return;
		MemoryReplaceResult done = nav.ReplaceMemoryAll(dir, find, replace, true, Vector<String>());
		if(done.ok && done.error.IsEmpty())
			PromptOK(Format("%d record(s) applied.", done.applied));
		else
			ErrorOK(done.error.IsEmpty() ? Format("%d record(s) applied before stopping.", done.applied)
			                             : done.error);
		Refresh(left.list.GetCursor());
		ShowDetail();
	}

	bool Key(dword key, int count) override
	{
		if(detail.IsEditing()) {
			if(key == K_CTRL_S) {
				SaveMemEdit();
				return true;
			}
			if(key == K_ESCAPE) {
				CancelMemEdit();
				return true;
			}
			if(key == K_ENTER || key == K_BACKSPACE)
				return false;   // the record editor needs both
		}
		if(key == K_F2) {
			NavNode n;
			if(Selected(n) && n.kind == NavNode::MEMORY_RECORD) {
				MemoryEditFlow(n.slug, n.title);
				return true;
			}
		}
		if(key == K_F4) {
			SearchKeyToggle();
			return true;
		}
		if(key == K_ENTER) {
			ActivateSelected();
			return true;
		}
		if(key == K_BACKSPACE) {
			if(human_mode || search_mode)
				return true;
			nav.Up();
			Refresh(0);
			return true;
		}
		if(key == K_ESCAPE) {
			// G3 F9: Esc used to Break() the whole app from ANY depth -- one stray
			// press killed navigation. Esc now climbs one level like users expect;
			// quitting stays an explicit act (window close / menu).
			if(!nav.AtRoot()) {
				nav.Up();
				Refresh(0);
			}
			return true;
		}
		return TopWindow::Key(key, count);
	}
};

// Headless checks for the memory side of NavModel (no dialogs): scopes, guarded
// edits, questionnaire penalties, delete freedom, search, replace-all, add.
static int RunMemoryChecks()
{
	String root = GetEnv("MANAGER_MEMORY_CHECK_ROOT");
	int fails = 0;
	if(root.IsEmpty()) {
		root = Format("/tmp/managerapp-memory-check-%d", MemoryNowEpoch());
		RealizeDirectory(root);
	}
	auto check = [&fails](bool ok, const char *what) {
		if(!ok) { Cerr() << "FAIL: " << what << "\n"; fails++; }
		return ok;
	};
	ManagerStore store;
	store.SetRootDir(root);
	Project project;
	project.slug = "memcheck/repo";
	project.org = "memcheck";
	project.title = "repo";
	project.status = "open";
	if(!check(store.SaveProject(project), "save fixture project")) return 1;
	if(!check(store.LoadAll(), "load fixture store")) return 1;

	ManagerNav nav(store);
	String personal_dir = AppendFileName(root, "user-memory");
	String project_dir = AppendFileName(AppendFileName(AppendFileName(root, "memcheck"), "repo"), "memory");

	// Navigation surfaces both scopes.
	bool seen_personal = false, seen_memory_section = false;
	for(const NavNode& n : nav.Children()) {
		if(n.kind == NavNode::SECTION && n.slug == ManagerNav::PersonalScopeSlug())
			seen_personal = true;
	}
	check(seen_personal, "root lists Personal memory");
	NavNode repo_node;
	repo_node.kind = NavNode::REPO;
	repo_node.slug = project.slug;
	nav.Enter(repo_node);
	for(const NavNode& n : nav.Children())
		if(n.kind == NavNode::SECTION && n.label == "Memory")
			seen_memory_section = true;
	check(seen_memory_section, "repo lists a Memory section");
	nav.Up();
	check(nav.CurrentMemoryDir().IsEmpty(), "CurrentMemoryDir empty outside memory scopes");

	// Org team-memory scope (G3 F8): a bound org lists a Memory section resolving to
	// <bound root>/user-memory, even when the org has no projects of its own.
	String team_root = AppendFileName(root, "teamroot");
	store.SetOrgRoot("emptyorg", team_root);
	NavNode org_empty;
	bool found_org = false;
	for(const NavNode& n : nav.Children())
		if(n.kind == NavNode::ORG && n.label == "emptyorg") { org_empty = n; found_org = true; }
	check(found_org, "project-less bound org listed");
	nav.Enter(org_empty);
	bool seen_team_mem = false;
	for(const NavNode& n : nav.Children())
		if(n.kind == NavNode::SECTION && n.label == "Memory" && ManagerNav::IsOrgMemorySlug(n.slug)) {
			seen_team_mem = true;
			check(nav.MemoryDirForSlug(n.slug) == AppendFileName(team_root, "user-memory"),
			      "org memory slug resolves to bound user-memory dir");
		}
	check(seen_team_mem, "org lists a team-Memory section");
	nav.Up();

	// Personal scope: add, edit, guard, penalty, delete.
	String error;
	check(nav.AddMemoryRecord(personal_dir, "clause", "the poisoned clause text", Vector<String>(), error),
	      "add personal record");
	check(!nav.AddMemoryRecord(personal_dir, "clause", "x", Vector<String>(), error), "duplicate add refused");
	MemoryRecord rec;
	check(MemoryGet(personal_dir, "clause", rec), "record readable");
	check(nav.EditMemoryRecord(personal_dir, "clause", "v2", Vector<String>(), error), "unguarded edit");
	check(rec.policy.questions.IsEmpty(), "no questions yet");

	Vector<MemoryQuestion> qs;
	MemoryQuestion q;
	q.question = "Why are you editing?";
	q.answer = "because Seppo says so";
	qs.Add(q);
	// Questionnaire-only protection: with an interval also set, the interval
	// refusal would fire first and the questionnaire would never be reached.
	check(nav.ProtectMemoryRecord(personal_dir, "clause", 0, qs, false, Vector<String>(), error),
	      "protect with questionnaire");
	Vector<String> empty_answers;
	Vector<String> wrong;
	wrong.Add("because I want power");
	check(!nav.EditMemoryRecord(personal_dir, "clause", "v3", empty_answers, error), "missing answers refused");
	check(!nav.EditMemoryRecord(personal_dir, "clause", "v3", wrong, error), "wrong answers refused");
	check(MemoryGet(personal_dir, "clause", rec) && rec.policy.penalty_until > MemoryNowEpoch(),
	      "wrong answer persisted a penalty");
	Vector<String> early_right;
	early_right.Add("because Seppo says so");
	check(!nav.EditMemoryRecord(personal_dir, "clause", "v3", early_right, error),
	      "right answers still refused inside the penalty window");
	// Lapsemanship: clear the penalty on disk, then the right answers apply.
	rec.policy.penalty_until = 0;
	check(MemorySaveRecord(rec, AppendFileName(personal_dir, MemoryFileName("clause"))), "clear penalty");
	Vector<String> right;
	right.Add(" because Seppo says so ");
	check(nav.EditMemoryRecord(personal_dir, "clause", "v3", right, error), "correct answers apply after lapse");
	check(!nav.ProtectMemoryRecord(personal_dir, "clause", 0, Vector<MemoryQuestion>(), false,
	                           empty_answers, error), "policy lowering is guarded");
	// Delete stays free even under protection -- the antidote path.
	check(nav.DeleteMemoryRecord(personal_dir, "clause"), "delete unguarded while protected");
	check(!MemoryGet(personal_dir, "clause", rec), "record gone");

	// Project scope through the navigation stack.
	NavNode mem_section;
	mem_section.kind = NavNode::SECTION;
	mem_section.slug = project.slug;
	mem_section.label = "Memory";
	check(nav.Enter(mem_section), "enter project Memory section");
	check(nav.CurrentMemoryDir() == project_dir, "CurrentMemoryDir resolves project scope");
	check(nav.CurrentMemorySlug() == project.slug, "CurrentMemorySlug resolves");
	error = String();
	check(nav.AddMemoryRecord(project_dir, "proj note", "alpha beta gamma", Vector<String>(), error),
	      "add project record");
	Vector<MemoryHit> hits = nav.SearchMemory(project_dir, "beta", "");
	check(hits.GetCount() == 1 && hits[0].name == "proj note", "search finds the record");
	hits = nav.SearchMemory(project_dir, "beta", "other-topic");
	check(hits.IsEmpty(), "topic filter excludes");
	MemoryReplaceResult plan = nav.ReplaceMemoryAll(project_dir, "gamma", "delta", false, Vector<String>());
	check(plan.ok && plan.changes.GetCount() == 1, "replace-all preview plans one change");
	MemoryReplaceResult done = nav.ReplaceMemoryAll(project_dir, "gamma", "delta", true, Vector<String>());
	check(done.ok && done.applied == 1, "replace-all applies when unguarded");
	NavNode leaf;
	leaf.kind = NavNode::MEMORY_RECORD;
	leaf.slug = project.slug;
	leaf.title = "proj note";
	String detail_text = nav.Detail(leaf);
	check(detail_text.Find("alpha beta delta") >= 0, "detail shows edited text");

	// Topic metadata: guarded replacement with trimming, search filter, persistence.
	Vector<String> topics_in;
	topics_in.Add(" ui ");
	topics_in.Add("smoke");
	check(nav.SetMemoryTopics(project_dir, "proj note", topics_in, Vector<String>(), error), "set topics");
	check(MemoryGet(project_dir, "proj note", rec) && rec.topics.GetCount() == 2 &&
	      rec.topics[0] == "ui" && rec.topics[1] == "smoke", "topics stored trimmed");
	hits = nav.SearchMemory(project_dir, "delta", "smoke");
	check(hits.GetCount() == 1, "topic filter finds by the new topic");
	check(nav.EditMemoryRecord(project_dir, "proj note", "alpha beta delta", Vector<String>(), error),
	      "rewrite the same text");
	check(MemoryGet(project_dir, "proj note", rec) && rec.topics.GetCount() == 2,
	      "text-only edit keeps topics");
	Vector<String> no_topics;
	check(nav.SetMemoryTopics(project_dir, "proj note", no_topics, Vector<String>(), error), "clear topics");
	check(MemoryGet(project_dir, "proj note", rec) && rec.topics.IsEmpty(), "blank list clears topics");
	check(!nav.Enter(leaf), "memory records are leaves");
	nav.Up();

	if(fails == 0)
		Cout() << "PASS: ManagerApp memory scopes, guards, penalties, delete, search, replace-all\n";
	else
		Cerr() << fails << " check(s) failed\n";
	return fails == 0 ? 0 : 1;
}

GUI_APP_MAIN
{
	if(GetEnv("MANAGERAPP_TASK80_TEST") == "1") {
		SetExitCode(RunTask80Checks());
		return;
	}
	if(GetEnv("MANAGERAPP_MEMORY_TEST") == "1") {
		SetExitCode(RunMemoryChecks());
		return;
	}
	ManagerAppWindow win;
	win.Run();
}
