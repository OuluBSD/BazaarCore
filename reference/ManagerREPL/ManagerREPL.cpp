#include "ManagerREPL.h"

static bool IsDigits(const String& s)
{
	if(s.IsEmpty())
		return false;
	for(int i = 0; i < s.GetCount(); i++)
		if(!IsDigit(s[i]))
			return false;
	return true;
}

static bool IsFlag(const String& s)
{
	return s.StartsWith("-");
}

static Vector<String> Tail(const Vector<String>& v, int from)
{
	Vector<String> r;
	for(int i = from; i < v.GetCount(); i++)
		r.Add(v[i]);
	return r;
}

static Vector<String> Join(const Vector<String>& head, const Vector<String>& tail)
{
	Vector<String> r;
	for(const String& s : head)
		r.Add(s);
	for(const String& s : tail)
		r.Add(s);
	return r;
}

struct OpenRow : Moveable<OpenRow> {
	int           score = 0;
	int           proj_idx = 0;
	int           phase = 0;
	int           seq = 0;
	bool          blocked = false;
	String        blocked_by;
	const Project* p = nullptr;
	const Task*    t = nullptr;
};

static bool IsOpenStatus(const String& s)
{
	return s != "done" && s != "cancelled";
}

static String Pad(const String& s, int w)
{
	String r = s;
	if(r.GetCount() < w)
		r.Cat(' ', w - r.GetCount());
	return r;
}

Vector<const Project*> ManagerRepl::SortedProjects() const
{
	Vector<const Project*> r;
	for(const Project& p : store.Projects())
		r.Add(&p);
	Sort(r, [](const Project* a, const Project* b) { return a->slug < b->slug; });
	return r;
}

ManagerRepl::ManagerRepl()
{
	repl.Prompt("manager> ");
	repl.MultilinePrompt("manager... ");
	repl.WhenCommand = THISBACK(OnLine);
}

void ManagerRepl::UpdatePrompt()
{
	String p = "manager";
	if(!ctx.project.IsEmpty()) {
		p << "[" << ctx.project;
		if(ctx.phase > 0) {
			p << " ph" << AsString(ctx.phase);
			if(ctx.task > 0)
				p << " t" << AsString(ctx.task);
		}
		p << "]";
	}
	repl.Prompt(p + "> ");
}

bool ManagerRepl::Load(String& err)
{
	String root;
	if(!ManagerLoadRoot(root)) {
		err = "Manager: cannot read configuration";
		return false;
	}
	store.SetRootDir(root);
	if(!store.LoadAll()) {
		err = "Manager: failed to load store from " + store.RootDir();
		return false;
	}
	return true;
}

Vector<String> ManagerRepl::Tokenize(const String& line, bool& valid)
{
	Vector<String> out;
	valid = true;
	try {
		CParser p(line);
		p.NoSkipComments();
		for(;;) {
			p.Spaces();
			if(p.IsEof())
				break;
			if(p.IsString()) {
				out.Add(p.ReadString());
				continue;
			}
			String tok;
			while(!p.IsEof() && !IsSpace(p.PeekChar()) && !p.IsString())
				tok.Cat(p.GetChar());
			out.Add(tok);
		}
	}
	catch(CParser::Error& e) {
		Cerr() << "Manager: " << e << "\n";
		out.Clear();
		valid = false;
	}
	return out;
}

// ---------- context: set / unset <kind> <num> ----------

int ManagerRepl::CmdContext(bool set, const String& kind, const Vector<String>& args)
{
	bool is_project = (kind == "project" || kind == "projects" || kind == "p");
	bool is_phase   = (kind == "phase"   || kind == "phases"   || kind == "ph");
	bool is_task    = (kind == "task"    || kind == "tasks"    || kind == "t");
	if(!is_project && !is_phase && !is_task) {
		Cerr() << "Manager: unknown kind '" << kind << "' (project|p, phase|ph, task|t)\n";
		return 1;
	}

	if(!set) {
		if(is_project)
			ctx = Context();
		else if(is_phase) {
			ctx.phase = 0;
			ctx.task = 0;
		}
		else
			ctx.task = 0;
		UpdatePrompt();
		return 0;
	}

	if(args.IsEmpty()) {
		Cerr() << "usage: set " << kind << " <num>\n";
		return 1;
	}

	if(is_project) {
		String slug;
		if(IsDigits(args[0])) {
			Vector<const Project*> sp = SortedProjects();
			int n = ScanInt(args[0]);
			if(n >= 1 && n <= sp.GetCount())
				slug = sp[n - 1]->slug;
		}
		else
			slug = store.ResolveProjectSlug(args[0]);
		if(slug.IsEmpty()) {
			Cerr() << "Manager: no project '" << args[0] << "' (use the number from list project)\n";
			return 1;
		}
		ctx.project = slug;
		ctx.phase = 0;
		ctx.task = 0;
		UpdatePrompt();
		Cout() << "project: " << slug << "\n";
		return 0;
	}

	if(ctx.project.IsEmpty()) {
		Cerr() << "Manager: set a project first (set project <num>)\n";
		return 1;
	}

	if(is_phase) {
		const Phase* ph = IsDigits(args[0]) ? store.FindPhase(ctx.project, ScanInt(args[0]))
		                                    : store.FindPhaseByTitle(ctx.project, args[0]);
		if(!ph) {
			Cerr() << "Manager: no phase '" << args[0] << "' in " << ctx.project << "\n";
			return 1;
		}
		ctx.phase = ph->seq;
		ctx.task = 0;
		UpdatePrompt();
		Cout() << "phase: " << AsString(ph->seq) << " " << ph->title << "\n";
		return 0;
	}

	const Task* t = IsDigits(args[0]) ? store.FindTask(ctx.project, ScanInt(args[0]))
	                                  : store.FindTaskByTitle(ctx.project, args[0]);
	if(!t) {
		Cerr() << "Manager: no task '" << args[0] << "' in " << ctx.project << "\n";
		return 1;
	}
	ctx.task = t->seq;
	ctx.phase = t->phase_seq;
	UpdatePrompt();
	Cout() << "task: " << AsString(t->seq) << " " << t->title << "\n";
	return 0;
}

// ---------- set <kind> <field> <value>, with context filling the leading arguments ----------

int ManagerRepl::CmdSetField(const String& kind, const Vector<String>& args)
{
	bool has_proj = !ctx.project.IsEmpty();
	if(kind == "package" || kind == "packages" || kind == "pkg") {
		// set package <idx|title> <field> <value> [note]; project comes from the context
		if(has_proj && args.GetCount() >= 3)
			return CmdSetPackage(store, Join(Vector<String>() << ctx.project, args));
		return CmdSetPackage(store, args);
	}
	if(kind == "project" || kind == "projects" || kind == "p") {
		if(args.GetCount() == 2 && has_proj)
			return CmdSetProject(store, Join(Vector<String>() << ctx.project, args));
		return CmdSetProject(store, args);
	}
	if(kind == "phase" || kind == "phases" || kind == "ph") {
		if(args.GetCount() == 2 && has_proj && ctx.phase > 0)
			return CmdSetPhase(store, Join(Vector<String>() << ctx.project << AsString(ctx.phase), args));
		if(args.GetCount() == 3 && has_proj)
			return CmdSetPhase(store, Join(Vector<String>() << ctx.project, args));
		return CmdSetPhase(store, args);
	}
	if(kind == "task" || kind == "tasks" || kind == "t") {
		if(args.GetCount() == 2 && has_proj && ctx.phase > 0 && ctx.task > 0)
			return CmdSetTask(store, Join(Vector<String>() << ctx.project << AsString(ctx.phase) << AsString(ctx.task), args));
		if(args.GetCount() == 3 && has_proj && ctx.phase > 0)
			return CmdSetTask(store, Join(Vector<String>() << ctx.project << AsString(ctx.phase), args));
		return CmdSetTask(store, args);
	}
	Cerr() << "Manager: unknown kind '" << kind << "'\n";
	return 1;
}

// ---------- compact numbered lists ----------

int ManagerRepl::CmdListOpen()
{
	Vector<OpenRow> rows;
	Vector<const Project*> ps = SortedProjects();
	for(int i = 0; i < ps.GetCount(); i++) {
		const Project& p = *ps[i];
		Vector<const Task*> ts = store.TasksFor(p.slug);
		for(const Task* t : ts) {
			if(!IsOpenStatus(t->status))
				continue;
			OpenRow r;
			r.score = ManagerPriorityScore(p, *t);
			r.proj_idx = i;
			r.phase = t->phase_seq;
			r.seq = t->seq;
			r.p = &p;
			r.t = t;
			// blocked when an open task in the same project links to this one
			for(const Task* u : ts)
				if(u->link_next_task == t->seq && IsOpenStatus(u->status)) {
					r.blocked = true;
					r.blocked_by = AsString(u->seq);
					break;
				}
			rows.Add(pick(r));
		}
	}
	Sort(rows, [](const OpenRow& a, const OpenRow& b) {
		if(a.blocked != b.blocked)
			return !a.blocked;
		if(a.score != b.score)
			return a.score < b.score;
		if(a.proj_idx != b.proj_idx)
			return a.proj_idx < b.proj_idx;
		if(a.phase != b.phase)
			return a.phase < b.phase;
		return a.seq < b.seq;
	});
	for(int i = 0; i < rows.GetCount(); i++) {
		const OpenRow& r = rows[i];
		String line = Pad(AsString(i + 1), 4) + Pad(r.p->slug, 30) + Pad("#" + AsString(r.seq), 6)
		            + Pad("s" + AsString(r.score), 5) + r.t->title + " [" + r.t->status + "]"
		            + " [" + r.t->participation + "]";
		if(r.blocked)
			line << " (blocked by #" << r.blocked_by << ")";
		Cout() << line << "\n";
	}
	return 0;
}

int ManagerRepl::CmdList(const String& kind, const Vector<String>& args)
{
	if(kind == "package" || kind == "packages" || kind == "pkg") {
		if(args.IsEmpty()) {
			if(ctx.project.IsEmpty()) {
				Cerr() << "Manager: set a project first (set project <num>) or give one: list package <project>\n";
				return 1;
			}
			return CmdListPackages(store, Vector<String>() << ctx.project);
		}
		return CmdListPackages(store, args);
	}
	bool show_all = false;
	bool explicit_args = false;
	for(const String& a : args) {
		if(a == "-a" || a == "--all")
			show_all = true;
		else if(!IsFlag(a))
			explicit_args = true;
	}

	if(kind == "open")
		return CmdListOpen();

	if(kind == "project" || kind == "projects" || kind == "p") {
		Vector<const Project*> ps = SortedProjects();
		for(int i = 0; i < ps.GetCount(); i++) {
			const Project& p = *ps[i];
			Cout() << Pad(AsString(i + 1), 3) << (p.slug == ctx.project ? "*" : " ") << " "
			       << Pad(p.slug, 34) << p.title << " [" << p.status << "]\n";
		}
		return 0;
	}

	if(ctx.project.IsEmpty() || explicit_args) {
		if(kind == "phase" || kind == "phases" || kind == "ph") {
			if(explicit_args)
				return CmdListPhases(store, args);
			Cerr() << "Manager: set a project first (set project <num>)\n";
			return 1;
		}
		if(explicit_args)
			return CmdListTasks(store, args);
		Cerr() << "Manager: set a project first (set project <num>)\n";
		return 1;
	}

	if(kind == "phase" || kind == "phases" || kind == "ph") {
		for(const Phase* ph : store.PhasesFor(ctx.project)) {
			Cout() << Pad(AsString(ph->seq), 3) << (ph->seq == ctx.phase ? "*" : " ") << " "
			       << ph->title << " [" << ph->status << "]\n";
		}
		return 0;
	}

	if(kind == "task" || kind == "tasks" || kind == "t") {
		for(const Task* t : store.TasksFor(ctx.project)) {
			if(ctx.phase > 0 && t->phase_seq != ctx.phase)
				continue;
			if(!show_all && t->status == "done")
				continue;
			Cout() << Pad(AsString(t->seq), 3) << (t->seq == ctx.task ? "*" : " ") << " "
			       << t->title << " [" << t->status << "] [" << t->participation << "]\n";
		}
		return 0;
	}

	Cerr() << "Manager: unknown kind '" << kind << "'\n";
	return 1;
}

// ---------- print <kind> [args], context fills the defaults ----------

int ManagerRepl::CmdPrint(const String& kind, const Vector<String>& args)
{
	if(kind == "package" || kind == "packages" || kind == "pkg") {
		if(args.IsEmpty()) {
			Cerr() << "usage: print package <idx|title>   (after set project)\n";
			return 1;
		}
		if(!ctx.project.IsEmpty() && args.GetCount() == 1)
			return CmdPrintPackage(store, Vector<String>() << ctx.project << args[0]);
		return CmdPrintPackage(store, args);
	}
	bool has_proj = !ctx.project.IsEmpty();
	if(kind == "project" || kind == "projects" || kind == "p") {
		if(args.IsEmpty() && has_proj)
			return CmdPrintProject(store, Vector<String>() << ctx.project);
		return CmdPrintProject(store, args);
	}
	if(kind == "phase" || kind == "phases" || kind == "ph") {
		if(args.IsEmpty() && has_proj && ctx.phase > 0)
			return CmdPrintPhase(store, Vector<String>() << ctx.project << AsString(ctx.phase));
		if(args.GetCount() == 1 && has_proj)
			return CmdPrintPhase(store, Vector<String>() << ctx.project << args[0]);
		return CmdPrintPhase(store, args);
	}
	if(kind == "task" || kind == "tasks" || kind == "t") {
		if(args.IsEmpty() && has_proj && ctx.phase > 0 && ctx.task > 0)
			return CmdPrintTask(store, Vector<String>() << ctx.project << AsString(ctx.phase) << AsString(ctx.task));
		if(args.GetCount() == 1 && has_proj && ctx.phase > 0)
			return CmdPrintTask(store, Vector<String>() << ctx.project << AsString(ctx.phase) << args[0]);
		if(args.GetCount() == 2 && has_proj)
			return CmdPrintTask(store, Join(Vector<String>() << ctx.project, args));
		return CmdPrintTask(store, args);
	}
	Cerr() << "Manager: unknown kind '" << kind << "'\n";
	return 1;
}

// ---------- add / remove with context ----------

int ManagerRepl::CmdAddRemove(bool add, const String& kind, const Vector<String>& args)
{
	bool has_proj = !ctx.project.IsEmpty();
	if(kind == "project" || kind == "projects" || kind == "p") {
		if(add)
			return CmdAddProject(store, args);
		return CmdRemoveProject(store, args);
	}
	if(kind == "phase" || kind == "phases" || kind == "ph") {
		if(add && has_proj)
			return CmdAddPhase(store, Join(Vector<String>() << ctx.project, args));
		if(!add && has_proj && args.GetCount() == 1)
			return CmdRemovePhase(store, Vector<String>() << ctx.project << args[0]);
		return add ? CmdAddPhase(store, args) : CmdRemovePhase(store, args);
	}
	if(kind == "task" || kind == "tasks" || kind == "t") {
		if(add && has_proj && ctx.phase > 0)
			return CmdAddTask(store, Join(Vector<String>() << ctx.project << AsString(ctx.phase), args));
		if(!add && has_proj && ctx.phase > 0 && args.GetCount() == 1)
			return CmdRemoveTask(store, Vector<String>() << ctx.project << AsString(ctx.phase) << args[0]);
		return add ? CmdAddTask(store, args) : CmdRemoveTask(store, args);
	}
	Cerr() << "Manager: unknown kind '" << kind << "'\n";
	return 1;
}

// ---------- dispatch ----------

int ManagerRepl::Execute(const Vector<String>& argv)
{
	if(argv.IsEmpty())
		return 0;
	String verb = argv[0];
	if(verb == "s")  verb = "set";
	if(verb == "u")  verb = "unset";
	if(verb == "l")  verb = "list";
	Vector<String> rest = Tail(argv, 1);

	if(verb == "help") {
		ShowHelp();
		return 0;
	}
	if(verb == "tutorial") {
		ShowTutorial();
		return 0;
	}
	if(verb == "config")
		return CmdConfig(rest);
	if(verb == "issue")
		return CmdIssue(store, rest);
	if(verb == "thread")
		return CmdThread(store, rest);
	if(verb == "memory")
		return CmdMemory(store, rest);
	if(verb == "roadmap")
		return CmdRoadmap(store, rest);

	if(verb == "git") {
		if(rest.IsEmpty()) {
			Cerr() << "Manager: git requires {commit,pull,push}\n";
			return 1;
		}
		String sub = rest[0];
		Vector<String> args = Tail(rest, 1);
		if(sub == "commit") return CmdGitCommit(store, args);
		if(sub == "pull")   return CmdGitPull(store, args);
		if(sub == "push")   return CmdGitPush(store, args);
		Cerr() << "Manager: unknown git subcommand '" << sub << "'\n";
		return 1;
	}

	if(verb == "next") {
		Vector<String> args = Tail(rest, (rest.IsEmpty() || rest[0] != "task") ? 0 : 1);
		if(args.IsEmpty() && !ctx.project.IsEmpty())
			args.Add(ctx.project);
		return CmdNextTask(store, args);
	}

	if(verb == "print" && rest.IsEmpty()) {
		// bare `print` shows the most specific selection
		if(!ctx.project.IsEmpty() && ctx.phase > 0 && ctx.task > 0)
			return CmdPrint("task", Vector<String>());
		if(!ctx.project.IsEmpty() && ctx.phase > 0)
			return CmdPrint("phase", Vector<String>());
		return CmdPrint("project", Vector<String>());
	}

	if(verb == "set" || verb == "unset" || verb == "list" || verb == "print" || verb == "add" || verb == "remove") {
		if(rest.IsEmpty()) {
			Cerr() << "Manager: " << verb << " requires {project,phase,task}\n";
			return 1;
		}
		String kind = rest[0];
		Vector<String> args = Tail(rest, 1);
		if(verb == "set") {
			if(args.GetCount() == 1)
				return CmdContext(true, kind, args);
			return CmdSetField(kind, args);
		}
		if(verb == "unset")
			return CmdContext(false, kind, args);
		if(verb == "list")
			return CmdList(kind, args);
		if(verb == "print")
			return CmdPrint(kind, args);
		return CmdAddRemove(verb == "add", kind, args);
	}

	Cerr() << "Manager: unknown command '" << verb << "' (try: help)\n";
	return 1;
}

void ManagerRepl::OnLine(const String& line)
{
	bool valid;
	Vector<String> argv = Tokenize(line, valid);
	if(!valid) {
		Cout() << "(exit 1)\n";
		return;
	}
	if(argv.IsEmpty())
		return;
	if(argv[0] == "exit" || argv[0] == "quit") {
		repl.Stop();
		return;
	}
	int rc = Execute(argv);
	if(rc != 0)
		Cout() << "(exit " << AsString(rc) << ")\n";
}

void ManagerRepl::ShowHelp()
{
	Cout() << "Manager REPL. Commands are Manager CLI verbs without the word 'Manager'.\n"
	       << "  list project                   numbered projects (number = position)\n"
	       << "  set project <num>              select project (also: s p <num>)\n"
	       << "  unset project                  clear project, phase and task (u p)\n"
	       << "  list open                      open tasks of all projects by priority score\n"
	       << "  list phase | list task [-a]    numbered phases or tasks of the selection\n"
	       << "  set phase <num|title>          select phase (s ph)\n"
	       << "  set task <num>                 select task (s t); also sets its phase\n"
	       << "  set task status done           set a field on the selected task\n"
	       << "  set task participation <value> set participation (agent-doable, human-operator-required, human-only)\n"
	       << "  list task | list open          show participation with each task\n"
	       << "  print | print phase | print task   show the selection\n"
	       << "  add phase|task <title...>      added to the selection\n"
	       << "  remove phase|task <num>        removed from the selection\n"
	       << "  next task                      next open task of the selected project\n"
	       << "  issue | thread | memory | roadmap | config | git | tutorial\n"
	       << "  help, exit (or quit)\n"
	       << "Quote arguments that contain spaces. Explicit CLI forms still work without a selection.\n";
}

void ManagerRepl::Run()
{
	Cout() << "Manager REPL. Type 'help' for commands, 'exit' to quit.\n";
	repl.Run();
}

CONSOLE_APP_MAIN
{
	ManagerRepl app;
	String err;
	if(!app.Load(err)) {
		Cerr() << err << "\n";
		SetExitCode(1);
		return;
	}
	app.Run();
}
