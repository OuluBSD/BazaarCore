#include "Manager.h"

using namespace Upp;

namespace {

void ShowHelp() {
	Cout() << "Manager - local project/phase/task tracker\n"
	       << "\n"
	       << "hierarchy: project -> phase -> task (all required)\n"
	       << "\n"
	       << "usage:\n"
	       << "  Manager add    project <org/repo> [field value ...] (visibility defaults private)\n"
	       << "  Manager add    phase   <project> <title> [field value ...]\n"
	       << "  Manager add    task    <project> <phase> <title> [field value ...]\n"
	       << "\n"
	       << "  Manager remove project <slug|title>\n"
	       << "  Manager remove phase   <project> <idx|title>\n"
	       << "  Manager remove task    <project> <phase> <idx|title>\n"
	       << "\n"
	       << "  Manager list   project\n"
	       << "  Manager list   phase   <project>\n"
	       << "  Manager list   task <project> [<phase|*>] [--all] [--status open,blocked]\n"
	       << "                     [--search <text>] [--group-by phase] [--verbose] [--pretty|--raw]\n"
	       << "\n"
	       << "  Manager set    project <slug|title>            <field> <value>\n"
	       << "  Manager set    phase   <project> <idx|title>   <field> <value>\n"
	       << "  Manager set    task    <project> <phase> <idx|title> <field> <value>\n"
	       << "\n"
	       << "  Manager print  project <slug|title>\n"
	       << "  Manager print  phase   <project> <idx|title>\n"
	       << "  Manager print  task    <project> <phase> <idx|title>\n"
	       << "\n"
	       << "  Manager next   task    <project>\n"
	       << "                 print the first task with status 'open' (phase seq,\n"
	       << "                 then task seq order), same format as print task.\n"
	       << "                 exits 2 when the queue is empty.\n"
	       << "\n"
	       << "configuration:\n"
	       << "  Manager config get roots\n"
	       << "  Manager config set root <path>   set private root (legacy alias)\n"
	       << "  Manager config set root private|public <path>\n"
	       << "  Default roots: private ~/Plans, public ~/OuluBSD/Plans\n"
	       << "  Configuration: ~/.config/manager/config.json\n"
	       << "\n"
	       << "roadmap:\n"
	       << "  Manager roadmap add    <org/repo> <version>\n"
	       << "  Manager roadmap list   <org/repo>\n"
	       << "  Manager roadmap show   <org/repo> <version>\n"
	       << "  Manager roadmap link   <org/repo> <version> <task-seq>\n"
	       << "  Manager roadmap unlink <org/repo> <version> <task-seq>\n"
	       << "  Version has numeric major.minor-group.minor components, e.g. 1.2.3.\n"
	       << "  Linked tasks form a checklist; status 'done' displays [x].\n"
	       << "\n"
	       << "examples:\n"
	       << "  Manager config set root ~/SeppoPakonen/Plans\n"
	       << "  Manager roadmap add OuluBSD/BazaarCore 1.0.0\n"
	       << "  Manager roadmap link OuluBSD/BazaarCore 1.0.0 1\n"
	       << "  Manager roadmap show OuluBSD/BazaarCore 1.0.0\n"
	       << "\n"
	       << "project memory:\n"
	       << "  Manager memory add    <org/repo> <name> <text>\n"
	       << "  Manager memory set    <org/repo> <name> <text>\n"
	       << "  Manager memory get    <org/repo> <name>\n"
	       << "  Manager memory delete <org/repo> <name>\n"
	       << "  Manager memory list   <org/repo>\n"
	       << "  Add creates a record; set replaces the text of an existing record.\n"
	       << "\n"
	       << "git:\n"
	       << "  Manager git commit --visibility private|public\n"
	       << "  Manager git {pull,push} --visibility private|public [extra args]\n"
	       << "  Commands operate only on the selected root.\n"
	       << "\n"
	       << "issues:\n"
	       << "  Manager issue add    <org/repo> <title> [description]\n"
	       << "  Manager issue list   <org/repo> [<status>]\n"
	       << "  Manager issue show   <org/repo> <id>\n"
	       << "  Manager issue set    <org/repo> <id> {title|description|status|references} <value>\n"
	       << "  Manager issue link   <org/repo> <id> task <task-seq>\n"
	       << "  Manager issue link   <org/repo> <id> commit <sha>\n"
	       << "  Manager issue unlink <org/repo> <id> task <task-seq>\n"
	       << "  Manager issue unlink <org/repo> <id> commit <sha>\n"
	       << "  Manager issue delete <org/repo> <id>\n"
	       << "  Issues are project-scoped and numbered; link tasks and commits to\n"
	       << "  keep task and commit context with the issue.\n"
	       << "\n"
	       << "thread handoff:\n"
	       << "  Manager thread add|show|delete <org/repo> <name>\n"
	       << "  Manager thread list <org/repo>\n"
	       << "  Manager thread get <org/repo> <name> <field>\n"
	       << "  Manager thread set <org/repo> <name> <field> <text>\n"
	       << "  Fields: context-files, next-moves, done, task-tree, blockers,\n"
	       << "          decisions, verification, questions, references.\n"
	       << "  Manager tutorial explains the workflow.\n"
	       << "\n"
	       << "orchestrator todos:\n"
	       << "  Manager todo add <project> [--task <org/repo/phase/task>] [--text <text>]\n"
	       << "                  [--priority N] [--depends-on ID|org/repo/todo-id[,..]]\n"
	       << "  Manager todo list|next|show <project> [id]\n"
	       << "  Manager todo activate|done|delete <project> <id>\n"
	       << "  Manager todo set <project> <id> {text|task|priority|state} <value>\n"
	       << "  Manager todo dependency <project> <id> {add|remove} <id|org/repo/todo-id>\n"
	       << "  Manager todo note <project> <id> {add <text>|list}\n"
	       << "  Manager todo validate <project>\n"
	       << "  Manager todo import-tasks <destination> <source> (migration helper; copies only)\n"
	       << "  Smaller priority numbers run first; unnumbered todos follow.\n"
	       << "  Dependencies may cross projects; public lists may only link public projects.\n"
	       << "  Dependencies must be done before an item is ready or active; missing external targets stay blocked.\n"
	       << "\n"
	       << "options:\n"
	       << "  -h, --help             show this help\n"
	       << "  -v, --verbose          verbose output\n"
	       << "\n"
	       << "project fields: title, description, status, visibility\n"
	       << "phase fields:   title, description, status\n"
	       << "task fields:    title, description, details, instructions, result,\n"
	       << "                status, link-next-task, phase\n"
	       << "\n"
	       << "data lives under the visibility-routed Plans root/<org>/<repo>/...\n";
}

} // namespace

#ifdef flagMAIN
CONSOLE_APP_MAIN {
	CommandLineArguments cmd;
	cmd.SetDescription("Local project/phase/task tracker");
	cmd.AddArg('h', "help",    false, "show this help");
	cmd.AddArg("help",    'h', "show this help", false);
	cmd.AddArg('v', "verbose", false, "verbose output");
	cmd.AddArg("verbose", 'v', "verbose output", false);
	cmd.AddArg('a', "all", false, "include completed tasks in task list");
	cmd.AddArg("all", 'a', "include completed tasks in task list", false);
	cmd.AddArg('p', "pretty", false, "pretty task list output");
	cmd.AddArg("pretty", 'p', "pretty task list output", false);
	cmd.AddArg('r', "raw", false, "raw JSON task list output");
	cmd.AddArg("raw", 'r', "raw JSON task list output", false);
	cmd.AddArg('s', "filter task status", true, "status[,status...]");
	cmd.AddArg("status", 's', "filter task status", true, "status[,status...]");
	cmd.AddArg('q', "search task text", true, "text");
	cmd.AddArg("search", 'q', "search task text", true, "text");
	cmd.AddArg('g', "group pretty task output", true, "phase");
	cmd.AddArg("group-by", 'g', "group pretty task output", true, "phase");
	cmd.AddArg('V', "git root visibility", true, "private|public");
	cmd.AddArg("visibility", 'V', "git root visibility", true, "private|public");
	// verb-driven grammar: do NOT pre-declare positionals — we want every
	// non-option token to land in GetRest() verbatim.
	cmd.SetStopOnPositional(true);

	if(!cmd.Parse()) {
		ShowHelp();
		SetExitCode(1);
		return;
	}

	if(cmd.IsArg('h') || cmd.IsArg("help")) {
		ShowHelp();
		return;
	}

	Vector<String> argv = cmd.GetRest();
	// GetRest() also picks up the very first positional — but with
	// stop_on_positional the parser halts at it, and last_index points
	// *before* it. Confirm by checking positionals; if the parser consumed
	// one as a Value, prepend it back so the verb is in argv[0].
	for(int i = 0; i < cmd.GetPositionalCount(); i++) {
		Value v = cmd.GetPositional(i);
		argv.Insert(0, v.Is<String>() ? v.ToString() : AsString(v));
	}
	bool task_list = argv.GetCount() >= 2 && argv[0] == "list" && argv[1] == "task";
	if(task_list) {
		if(cmd.IsArg('a') || cmd.IsArg("all")) argv.Add("--all");
		if(cmd.IsArg('p') || cmd.IsArg("pretty")) argv.Add("--pretty");
		if(cmd.IsArg('r') || cmd.IsArg("raw")) argv.Add("--raw");
		if(cmd.IsArg('v') || cmd.IsArg("verbose")) argv.Add("--verbose");
		if(cmd.IsArg('s') || cmd.IsArg("status")) { argv.Add("--status"); argv.Add(cmd.GetArg('s')); }
		if(cmd.IsArg('q') || cmd.IsArg("search")) { argv.Add("--search"); argv.Add(cmd.GetArg('q')); }
		if(cmd.IsArg('g') || cmd.IsArg("group-by")) { argv.Add("--group-by"); argv.Add(cmd.GetArg('g')); }
	}
	if(argv.GetCount() >= 2 && argv[0] == "git" && (cmd.IsArg('V') || cmd.IsArg("visibility"))) {
		argv.Add("--visibility");
		argv.Add(cmd.GetArg('V'));
	}

	if(argv.IsEmpty()) {
		ShowHelp();
		return;
	}

	String verb = argv[0];
	argv.Remove(0);
	if(verb == "tutorial") {
		if(!argv.IsEmpty()) { Cerr() << "usage: Manager tutorial\n"; SetExitCode(1); return; }
		ShowTutorial();
		return;
	}
	if(verb == "config") {
		SetExitCode(CmdConfig(argv));
		return;
	}

	ManagerStore store;
	ManagerRoots roots;
	if(!ManagerLoadRoots(roots)) { SetExitCode(1); return; }
	store.SetRoots(roots.private_root, roots.public_root);
	if(!store.LoadAll()) {
		Cerr() << "Manager: failed to load configured Plans roots\n";
		SetExitCode(1);
		return;
	}

	int rc = 0;

	if(verb == "todo") {
		rc = CmdTodo(store, argv);
	}
	else if(verb == "issue") {
		rc = CmdIssue(store, argv);
	}
	else if(verb == "thread") {
		rc = CmdThread(store, argv);
	}
	else if(verb == "memory") {
		rc = CmdMemory(store, argv);
	}
	else if(verb == "roadmap") {
		rc = CmdRoadmap(store, argv);
	}
	else if(verb == "add" || verb == "remove" || verb == "list" || verb == "set" || verb == "print") {
		if(argv.IsEmpty()) {
			Cerr() << "Manager: " << verb << " requires {project,phase,task}\n";
			ShowHelp();
			SetExitCode(1);
			return;
		}
		String kind = argv[0];
		argv.Remove(0);

		bool is_project = (kind == "project" || kind == "projects");
		bool is_phase   = (kind == "phase"   || kind == "phases");
		bool is_task    = (kind == "task"    || kind == "tasks");
		if(!is_project && !is_phase && !is_task) {
			Cerr() << "Manager: unknown kind '" << kind << "' (expected project, phase or task)\n";
			SetExitCode(1);
			return;
		}

		if(verb == "add") {
			rc = is_project ? CmdAddProject(store, argv)
			     : is_phase ? CmdAddPhase(store, argv)
			     :            CmdAddTask(store, argv);
		}
		else if(verb == "remove") {
			rc = is_project ? CmdRemoveProject(store, argv)
			     : is_phase ? CmdRemovePhase(store, argv)
			     :            CmdRemoveTask(store, argv);
		}
		else if(verb == "list") {
			rc = is_project ? CmdListProjects(store, argv)
			     : is_phase ? CmdListPhases(store, argv)
			     :            CmdListTasks(store, argv);
		}
		else if(verb == "set") {
			rc = is_project ? CmdSetProject(store, argv)
			     : is_phase ? CmdSetPhase(store, argv)
			     :            CmdSetTask(store, argv);
		}
		else /* print */ {
			rc = is_project ? CmdPrintProject(store, argv)
			     : is_phase ? CmdPrintPhase(store, argv)
			     :            CmdPrintTask(store, argv);
		}
	}
	else if(verb == "next") {
		if(argv.IsEmpty()) {
			Cerr() << "Manager: next requires a kind (task)\n";
			ShowHelp();
			SetExitCode(1);
			return;
		}
		String kind = argv[0];
		argv.Remove(0);
		if(kind == "task" || kind == "tasks")
			rc = CmdNextTask(store, argv);
		else {
			Cerr() << "Manager: next is defined for tasks only, not '" << kind << "'\n";
			rc = 1;
		}
	}
	else if(verb == "git") {
		if(argv.IsEmpty()) {
			Cerr() << "Manager: git requires {commit,pull,push}\n";
			ShowHelp();
			SetExitCode(1);
			return;
		}
		String sub = argv[0];
		argv.Remove(0);
		if(sub == "commit")      rc = CmdGitCommit(store, argv);
		else if(sub == "pull")   rc = CmdGitPull(store, argv);
		else if(sub == "push")   rc = CmdGitPush(store, argv);
		else {
			Cerr() << "Manager: unknown git subcommand '" << sub << "'\n";
			rc = 1;
		}
	}
	else if(verb == "help") {
		ShowHelp();
	}
	else {
		Cerr() << "Manager: unknown verb '" << verb << "'\n";
		ShowHelp();
		rc = 1;
	}

	if(rc != 0)
		SetExitCode(rc);
}
#endif
