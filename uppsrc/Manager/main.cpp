#include "Manager.h"

using namespace Upp;

namespace {

void ShowHelp() {
	Cout() << "Manager - local project/phase/task tracker\n"
	       << "\n"
	       << "hierarchy: project -> phase -> task (all required)\n"
	       << "\n"
	       << "usage:\n"
	       << "  Manager add    project <org/repo> [field value ...]\n"
	       << "  Manager add    phase   <project> <title> [field value ...]\n"
	       << "  Manager add    task    <project> <phase> <title> [field value ...]\n"
	       << "\n"
	       << "  Manager scan    packages [--dry-run]           add new <title>/<title>.upp packages\n"
	       << "  Manager list    package <project>              packages by priority score\n"
	       << "  Manager list    open [flags]                   open tasks across all projects by priority\n"
	       << "  Manager print   package <project> <idx|title>\n"
	       << "  Manager set     package <project> <idx|title> <field> <value> [note]\n"
	       << "  Manager sync    package <project> [<title>]    write description/colour to .upp\n"
	       << "\n"
	       << "  Manager remove project <slug|title>\n"
	       << "  Manager remove phase   <project> <idx|title>\n"
	       << "  Manager remove task    <project> <phase> <idx|title>\n"
	       << "\n"
	       << "  Manager list   project\n"
	       << "  Manager list   phase   <project>\n"
	       << "  Manager list   task    <project> [<phase>] [-a|--all] [-p|--pretty|-r|--raw] [--verbose]\n"
	       << "                 hides done tasks; shows title/status only by default\n"
	       << "                 AI_AGENT/AGENT env selects JSON; --verbose adds descriptions\n"
	       << "  Manager list   open    [-a|--all] [-p|--pretty|-r|--raw] [--verbose]\n"
	       << "                 sorts by urgency + strategy (1-5, unset counts as 3); open linked predecessors block successors\n"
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
	       << "  Manager config get root          show the current data root\n"
	       << "  Manager config set root <path>   set the data root\n"
	       << "  Manager config get roots         show the root plus per-org bindings\n"
	       << "  Manager config bind <org> <dir>  store <org>'s projects under <dir>\n"
	       << "  Manager config unbind <org>      drop an org binding (falls back to root)\n"
	       << "  Manager config get remote        show the remote-manager host marker\n"
	       << "  Manager config set remote <h|->  mark data as served by host <h> ('-' clears);\n"
	       << "                 every invocation then prints '[remote manager @ <h>]' on stderr\n"
	       << "  Default root: ~/Plans\n"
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
	       << "memory (project and personal):\n"
	       << "  Manager memory add    <target> <name> <text>\n"
	       << "  Manager memory set    <target> <name> <text>\n"
	       << "  Manager memory get    <target> <name>\n"
	       << "  Manager memory delete <target> <name>\n"
	       << "  Manager memory list   <target>\n"
	       << "  Manager memory search <target> <query> [--topic <topic>]\n"
	       << "  Manager memory protect <target> <name> <interval-secs|ask <q> <a>|unask <i>>\n"
	       << "  Manager memory unprotect <target> <name>\n"
	       << "  Manager memory replaceall <target> <find> <replace> [--apply]\n"
	       << "  Manager memory import <workspace-dir> [target]\n"
	       << "  Manager memory topics <target> <name> [comma,separated,topics]\n"
	       << "  target is <org/repo> or 'personal' for the root-level personal memory\n"
	       << "  (stored under <root>/user-memory/). Add creates a record; set replaces\n"
	       << "  the text of an existing one; topics replaces a record's topic list while\n"
	       << "  keeping its text. Protected records refuse edits inside their\n"
	       << "  minimum interval and ask their questionnaire on stdin -- every answer\n"
	       << "  must be correct, a wrong answer extends a penalty window. Changing the\n"
	       << "  protection is itself a guarded edit. Delete stays unguarded so a bad\n"
	       << "  record can always be erased; git history is the audit trail.\n"
	       << "\n"
	       << "human-input records (verbatim human messages, linked to projects/phases/tasks):\n"
	       << "  Manager human add  <text|-> [kind:ref ...]   (- reads text from stdin)\n"
	       << "  Manager human list\n"
	       << "  Manager human show <id>\n"
	       << "  Manager human link <id> kind:ref [kind:ref ...]\n"
	       << "  kind is project|repo, phase or task; refs are org/repo, org/repo#seq.\n"
	       << "\n"
	       << "git:\n"
	       << "  Manager git {commit,pull,push} [extra git args]\n"
	       << "  Commands walk the default root plus every bound-org root: commit\n"
	       << "  makes one commit per repository with a generated message, pull/push\n"
	       << "  run once per repository and report each outcome.\n"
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
	       << "options:\n"
	       << "  -h, --help             show this help\n"
	       << "  -v, --verbose          verbose output\n"
	       << "\n"
	       << "project fields: title, description, status\n"
	       << "phase fields:   title, description, status\n"
	       << "task fields:    title, description, details, instructions, result,\n"
	       << "                status, link-next-task, phase, urgency, participation\n"
	       << "\n"
	       << "data lives under <configured-root>/<org>/<repo>/...\n";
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
	// The general parser consumes options even when they precede the command;
	// forward task-list switches to its command-level option handling.
	bool task_list = argv.GetCount() >= 2 && argv[0] == "list" && argv[1] == "task";
	bool open_task_list = argv.GetCount() >= 2 && argv[0] == "list" && argv[1] == "open";
	if(task_list || open_task_list) {
		if(cmd.IsArg('a') || cmd.IsArg("all")) argv.Add("--all");
		if(cmd.IsArg('p') || cmd.IsArg("pretty")) argv.Add("--pretty");
		if(cmd.IsArg('r') || cmd.IsArg("raw")) argv.Add("--raw");
		if(cmd.IsArg('v') || cmd.IsArg("verbose")) argv.Add("--verbose");
	}

	if(argv.IsEmpty()) {
		ShowHelp();
		return;
	}

	// Remote-data marker goes to stderr so machine-readable stdout (--raw, AI_AGENT
	// JSON) stays parseable while humans still see the warning on their terminal.
	String remote_host = ManagerRemoteHost();
	if(!remote_host.IsEmpty())
		Cerr() << "[remote manager @" << remote_host << "] data roots are served remotely\n";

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
	String root;
	if(!ManagerLoadRoot(root)) { SetExitCode(1); return; }
	store.SetRootDir(root);
	store.ApplyConfigBindings();
	if(!store.LoadAll()) {
		Cerr() << "Manager: failed to load store from " << store.RootDir() << "\n";
		SetExitCode(1);
		return;
	}

	int rc = 0;

	if(verb == "issue") {
		rc = CmdIssue(store, argv);
	}
	else if(verb == "thread") {
		rc = CmdThread(store, argv);
	}
	else if(verb == "memory") {
		rc = CmdMemory(store, argv);
	}
	else if(verb == "human") {
		rc = CmdHuman(store, argv);
	}
	else if(verb == "roadmap") {
		rc = CmdRoadmap(store, argv);
	}
	else if(verb == "scan") {
		if(argv.IsEmpty() || (argv[0] != "packages" && argv[0] != "package")) {
			Cerr() << "Manager: scan requires packages\n";
			SetExitCode(1);
			return;
		}
		rc = CmdScanPackages(store, argv);
	}
	else if(verb == "sync") {
		if(argv.IsEmpty() || (argv[0] != "packages" && argv[0] != "package")) {
			Cerr() << "Manager: sync requires package\n";
			SetExitCode(1);
			return;
		}
		rc = CmdSyncPackage(store, argv);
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
		bool is_package = (kind == "package" || kind == "packages");
		bool is_open    = (kind == "open");
		if(!is_project && !is_phase && !is_task && !is_package && !(verb == "list" && is_open)) {
			Cerr() << "Manager: unknown kind '" << kind << "' (expected project, phase, task or package)\n";
			SetExitCode(1);
			return;
		}

		if(is_package) {
			if(verb == "list")        rc = CmdListPackages(store, argv);
			else if(verb == "set")    rc = CmdSetPackage(store, argv);
			else if(verb == "print")  rc = CmdPrintPackage(store, argv);
			else {
				Cerr() << "Manager: packages are added by 'scan packages' and changed with 'set package'\n";
				rc = 1;
			}
		}
		else if(verb == "add") {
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
			rc = is_open ? CmdListOpen(store, argv)
			     : is_project ? CmdListProjects(store, argv)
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
