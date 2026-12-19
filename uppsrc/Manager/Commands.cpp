#include "Manager.h"

#ifdef PLATFORM_POSIX
#include <unistd.h>
#elif defined(PLATFORM_WIN32)
#include <io.h>
#endif

NAMESPACE_UPP

namespace {

int ResolvePhaseSeq(ManagerStore& store, const String& project_slug, const String& id) {
	int seq = ScanInt(id);
	if(seq > 0 && store.FindPhase(project_slug, seq))
		return seq;
	const Phase* p = store.FindPhaseByTitle(project_slug, id);
	if(p) return p->seq;
	return 0;
}

int ResolveTaskSeq(ManagerStore& store, const String& project_slug, const String& id) {
	int seq = ScanInt(id);
	if(seq > 0 && store.FindTask(project_slug, seq))
		return seq;
	const Task* t = store.FindTaskByTitle(project_slug, id);
	if(t) return t->seq;
	return 0;
}

void PrintProject(const Project& p) {
	Cout() << "[" << p.slug << "] " << p.title << "\n";
	Cout() << "    status: " << (p.status.IsEmpty() ? String("open") : p.status) << "\n";
	if(!p.description.IsEmpty()) Cout() << "    description: " << p.description << "\n";
}

void PrintPhase(const Phase& p) {
	Cout() << "[" << p.seq << "] " << p.title << "\n";
	Cout() << "    status: " << (p.status.IsEmpty() ? String("open") : p.status) << "\n";
	if(!p.description.IsEmpty()) Cout() << "    description: " << p.description << "\n";
}

void PrintTask(const Task& t) {
	Cout() << "[" << t.seq << "] " << t.title << "\n";
	Cout() << "    status: " << (t.status.IsEmpty() ? String("open") : t.status) << "\n";
	if(t.phase_seq > 0)           Cout() << "    phase: " << t.phase_seq << "\n";
	if(!t.description.IsEmpty())  Cout() << "    description: " << t.description << "\n";
	if(!t.details.IsEmpty())      Cout() << "    details: " << t.details << "\n";
	if(!t.instructions.IsEmpty()) Cout() << "    instructions: " << t.instructions << "\n";
	if(t.link_next_task > 0)      Cout() << "    next: task " << t.link_next_task << "\n";
}

} // namespace

// ============================================================================
// add
// ============================================================================

int CmdAddProject(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 1) {
		Cerr() << "usage: Manager add project <title> [field value ...]\n";
		return 1;
	}

	Project p;
	p.title = args[0];
	p.slug = p.title;
	Vector<String> parts = Split(p.slug, '/');
	if(parts.GetCount() != 2 || parts[0].IsEmpty() || parts[1].IsEmpty() || parts[0] == "." || parts[0] == ".." || parts[1] == "." || parts[1] == "..") {
		Cerr() << "Manager: project must be <org>/<repo>\n";
		return 1;
	}
	for(int i = 0; i < p.slug.GetCount(); i++) {
		int c = p.slug[i];
		if(!IsAlNum(c) && c != '-' && c != '_' && c != '.' && c != '/') {
			Cerr() << "Manager: invalid project identifier\n"; return 1;
		}
	}
	p.org = parts[0];
	p.status = "open";

	if(store.FindProject(p.slug)) {
		Cerr() << "Manager: project with slug '" << p.slug << "' already exists\n";
		return 1;
	}

	for(int i = 1; i + 1 < args.GetCount(); i += 2) {
		String field = args[i];
		String value = args[i + 1];
		if(field == "title")            { p.title = value; }
		else if(field == "description") p.description = value;
		else if(field == "status")      p.status = value;
		else {
			Cerr() << "Manager: unknown project field '" << field << "'\n";
			return 1;
		}
	}

	if(!store.SaveProject(p)) return 1;
	Cout() << "added project " << p.slug << " \"" << p.title << "\"\n";
	return 0;
}

int CmdAddPhase(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 2) {
		Cerr() << "usage: Manager add phase <project> <title> [field value ...]\n";
		return 1;
	}

	String project_slug = store.ResolveProjectSlug(args[0]);
	if(project_slug.IsEmpty()) {
		Cerr() << "Manager: project '" << args[0] << "' not found\n";
		return 1;
	}

	Phase p;
	p.project = project_slug;
	p.seq = store.NextPhaseSeq(project_slug);
	p.title = args[1];
	p.slug = ManagerSlugify(p.title);
	p.status = "open";

	for(int i = 2; i + 1 < args.GetCount(); i += 2) {
		String field = args[i];
		String value = args[i + 1];
		if(field == "title")            { p.title = value; p.slug = ManagerSlugify(value); }
		else if(field == "description") p.description = value;
		else if(field == "status")      p.status = value;
		else {
			Cerr() << "Manager: unknown phase field '" << field << "'\n";
			return 1;
		}
	}

	if(!store.SavePhase(p)) return 1;
	Cout() << "added phase " << p.seq << " \"" << p.title << "\" to project " << project_slug << "\n";
	return 0;
}

int CmdAddTask(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 3) {
		Cerr() << "usage: Manager add task <project> <phase> <title> [field value ...]\n";
		return 1;
	}

	String project_slug = store.ResolveProjectSlug(args[0]);
	if(project_slug.IsEmpty()) {
		Cerr() << "Manager: project '" << args[0] << "' not found\n";
		return 1;
	}

	int phase_seq = ResolvePhaseSeq(store, project_slug, args[1]);
	if(phase_seq <= 0) {
		Cerr() << "Manager: phase '" << args[1] << "' not found in project " << project_slug << "\n";
		return 1;
	}

	Task t;
	t.project = project_slug;
	t.phase_seq = phase_seq;
	t.seq = store.NextTaskSeq(project_slug);
	t.title = args[2];
	t.slug = ManagerSlugify(t.title);
	t.status = "open";
	t.link_next_task = t.seq + 1;

	for(int i = 3; i + 1 < args.GetCount(); i += 2) {
		String field = args[i];
		String value = args[i + 1];
		if(field == "title")            { t.title = value; t.slug = ManagerSlugify(value); }
		else if(field == "description") t.description = value;
		else if(field == "details")     t.details = value;
		else if(field == "instructions") t.instructions = value;
		else if(field == "result")      t.result = value;
		else if(field == "status")      t.status = value;
		else if(field == "participation") {
			if(!IsValidTaskParticipation(value)) {
				Cerr() << "Manager: participation must be agent-doable, human-operator-required, or human-only\n";
				return 1;
			}
			t.participation = value;
		}
		else if(field == "urgency") {
			int n = ScanInt(value);
			if(n < 0 || n > 5) { Cerr() << "Manager: urgency must be 1-5 (0 clears)\n"; return 1; }
			t.urgency = n;
		}
		else if(field == "link-next-task") {
			int n = ScanInt(value);
			if(n <= 0) { Cerr() << "Manager: link-next-task must be a positive seq\n"; return 1; }
			t.link_next_task = n;
		}
		else if(field == "phase") {
			int n = ResolvePhaseSeq(store, project_slug, value);
			if(n <= 0) { Cerr() << "Manager: phase '" << value << "' not found\n"; return 1; }
			t.phase_seq = n;
		}
		else {
			Cerr() << "Manager: unknown task field '" << field << "'\n";
			return 1;
		}
	}

	if(!store.SaveTask(t) || !store.LoadAll()) return 1;
	Cout() << "added task " << t.seq << " \"" << t.title << "\" to project "
	       << project_slug << " phase " << phase_seq << "\n";
	return 0;
}

// ============================================================================
// remove
// ============================================================================

int CmdRemoveProject(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 1) {
		Cerr() << "usage: Manager remove project <slug|title>\n";
		return 1;
	}
	String slug = store.ResolveProjectSlug(args[0]);
	if(slug.IsEmpty()) {
		Cerr() << "Manager: project '" << args[0] << "' not found\n";
		return 1;
	}
	if(!store.DeleteProject(slug)) {
		Cerr() << "Manager: failed to delete project " << slug << "\n";
		return 1;
	}
	Cout() << "removed project " << slug << "\n";
	return 0;
}

int CmdRemovePhase(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 2) {
		Cerr() << "usage: Manager remove phase <project> <idx|title>\n";
		return 1;
	}
	String project_slug = store.ResolveProjectSlug(args[0]);
	if(project_slug.IsEmpty()) {
		Cerr() << "Manager: project '" << args[0] << "' not found\n";
		return 1;
	}
	int seq = ResolvePhaseSeq(store, project_slug, args[1]);
	if(seq <= 0) {
		Cerr() << "Manager: phase '" << args[1] << "' not found in project " << project_slug << "\n";
		return 1;
	}
	// refuse if tasks still point at this phase
	if(!store.TasksForPhase(project_slug, seq).IsEmpty()) {
		Cerr() << "Manager: phase " << seq << " still has tasks in project " << project_slug
		       << " — remove or reassign them first\n";
		return 1;
	}
	if(!store.DeletePhase(project_slug, seq)) {
		Cerr() << "Manager: failed to delete phase " << seq << "\n";
		return 1;
	}
	Cout() << "removed phase " << seq << " from project " << project_slug << "\n";
	return 0;
}

int CmdRemoveTask(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 3) {
		Cerr() << "usage: Manager remove task <project> <phase> <idx|title>\n";
		return 1;
	}
	String project_slug = store.ResolveProjectSlug(args[0]);
	if(project_slug.IsEmpty()) {
		Cerr() << "Manager: project '" << args[0] << "' not found\n";
		return 1;
	}
	int phase_seq = ResolvePhaseSeq(store, project_slug, args[1]);
	if(phase_seq <= 0) {
		Cerr() << "Manager: phase '" << args[1] << "' not found in project " << project_slug << "\n";
		return 1;
	}
	int seq = ResolveTaskSeq(store, project_slug, args[2]);
	if(seq <= 0) {
		Cerr() << "Manager: task '" << args[2] << "' not found in project " << project_slug << "\n";
		return 1;
	}
	// sanity: verify the task actually belongs to the named phase
	const Task* t = store.FindTask(project_slug, seq);
	ASSERT(t);
	if(t->phase_seq != phase_seq) {
		Cerr() << "Manager: task " << seq << " is in phase " << t->phase_seq
		       << ", not phase " << phase_seq << "\n";
		return 1;
	}
	if(!store.DeleteTask(project_slug, seq)) {
		Cerr() << "Manager: failed to delete task " << seq << "\n";
		return 1;
	}
	Cout() << "removed task " << seq << " from project " << project_slug << "\n";
	return 0;
}

// ============================================================================
// list
// ============================================================================

int CmdListProjects(ManagerStore& store, const Vector<String>& args) {
	const auto& projects = store.Projects();
	if(projects.IsEmpty()) {
		Cout() << "no projects (store: " << store.RootDir() << ")\n";
		return 0;
	}
	Cout() << "projects (" << projects.GetCount() << "):\n";
	for(const auto& p : projects)
		PrintProject(p);
	return 0;
}

int CmdListPhases(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 1) {
		Cerr() << "usage: Manager list phase <project>\n";
		return 1;
	}
	String project_slug = store.ResolveProjectSlug(args[0]);
	if(project_slug.IsEmpty()) {
		Cerr() << "Manager: project '" << args[0] << "' not found\n";
		return 1;
	}
	Vector<const Phase*> phases = store.PhasesFor(project_slug);
	if(phases.IsEmpty()) {
		Cout() << "no phases in project " << project_slug << "\n";
		return 0;
	}
	Cout() << "phases in project " << project_slug << " (" << phases.GetCount() << "):\n";
	for(const Phase* p : phases)
		PrintPhase(*p);
	return 0;
}

int CmdListTasks(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 1) {
		Cerr() << "usage: Manager list task <project> [<phase>] [-a|--all] [-p|--pretty|-r|--raw] [--verbose]\n";
		return 1;
	}
	bool all = false, pretty = false, raw = false, verbose = false;
	Vector<String> positional;
	for(const String& arg : args) {
		if(arg == "-a" || arg == "--all") all = true;
		else if(arg == "-p" || arg == "--pretty") pretty = true;
		else if(arg == "-r" || arg == "--raw") raw = true;
		else if(arg == "-v" || arg == "--verbose" || arg == "-d" || arg == "--description") verbose = true;
		else positional.Add(arg);
	}
	if(positional.IsEmpty() || (pretty && raw)) {
		Cerr() << "Manager: provide a project and choose at most one of --pretty or --raw\n";
		return 1;
	}
	String project_slug = store.ResolveProjectSlug(positional[0]);
	if(project_slug.IsEmpty()) {
		Cerr() << "Manager: project '" << positional[0] << "' not found\n";
		return 1;
	}

	Vector<const Task*> tasks;
	String scope_desc = "project " + project_slug;
	if(positional.GetCount() >= 2 && positional[1] != "*") {
		int phase_seq = ResolvePhaseSeq(store, project_slug, positional[1]);
		if(phase_seq <= 0) {
			Cerr() << "Manager: phase '" << positional[1] << "' not found in project " << project_slug << "\n";
			return 1;
		}
		tasks = store.TasksForPhase(project_slug, phase_seq);
		scope_desc << " phase " << phase_seq;
	}
	else {
		tasks = store.TasksFor(project_slug);
	}
	if(positional.GetCount() > 2) {
		Cerr() << "Manager: too many arguments for list task\n";
		return 1;
	}

	Vector<const Task*> visible;
	for(const Task* t : tasks)
		if(all || t->status != "done") visible.Add(t);

	// Raw JSON is the default for agent sessions; humans get a compact list.
	String agent = GetEnv("AI_AGENT");
	if(agent.IsEmpty()) agent = GetEnv("AGENT");
	bool agent_mode = !agent.IsEmpty() && agent != "0" && agent != "false" && agent != "no";
	if(!pretty && !raw) raw = agent_mode;
	else if(pretty) raw = false;

	if(raw) {
		ValueArray out;
		for(const Task* t : visible) {
			ValueMap row;
			row.Add("seq", t->seq);
			row.Add("phase", t->phase_seq);
			row.Add("title", t->title);
			row.Add("status", t->status.IsEmpty() ? String("open") : t->status);
			row.Add("participation", t->participation);
			if(verbose) {
				row.Add("description", t->description);
				row.Add("details", t->details);
				row.Add("instructions", t->instructions);
			}
			out.Add(row);
		}
		Cout() << AsJSON(out, true) << "\n";
		return 0;
	}

	if(visible.IsEmpty()) {
		Cout() << "no " << (all ? "tasks" : "open tasks") << " in " << scope_desc << "\n";
		return 0;
	}
	bool color = !GetEnv("NO_COLOR").GetCount() && GetEnv("TERM") != "" && GetEnv("TERM") != "dumb";
#ifdef PLATFORM_POSIX
	color = color && isatty(STDOUT_FILENO);
#elif defined(PLATFORM_WIN32)
	color = color && _isatty(_fileno(stdout));
#endif
	for(const Task* t : visible) {
		String status = t->status.IsEmpty() ? String("open") : t->status;
		const char *bg = status == "done" ? "42" : status == "blocked" ? "41" :
		                 status == "in-progress" ? "43" : "44";
		if(color)
			Cout() << "\033[1m[" << t->seq << "]\033[0m \033[30;" << bg << "m " << status << " \033[0m ";
		else
			Cout() << "[" << t->seq << "] [" << status << "] ";
		Cout() << t->title << " [" << t->participation << "]\n";
		if(verbose && !t->description.IsEmpty())
			Cout() << "    " << t->description << "\n";
	}
	return 0;
}

int CmdListOpen(ManagerStore& store, const Vector<String>& args)
{
	bool all = false, pretty = false, raw = false, verbose = false;
	for(const String& arg : args) {
		if(arg == "-a" || arg == "--all") all = true;
		else if(arg == "-p" || arg == "--pretty") pretty = true;
		else if(arg == "-r" || arg == "--raw") raw = true;
		else if(arg == "-v" || arg == "--verbose" || arg == "-d" || arg == "--description") verbose = true;
		else {
			Cerr() << "usage: Manager list open [-a|--all] [-p|--pretty|-r|--raw] [--verbose]\n";
			return 1;
		}
	}
	if(pretty && raw) {
		Cerr() << "Manager: choose at most one of --pretty or --raw\n";
		return 1;
	}

	struct OpenTaskRow : Moveable<OpenTaskRow> {
		const Project* project = nullptr;
		const Task* task = nullptr;
		int project_order = 0;
		int score = 0;
		int urgency = ManagerDefaultScale;
		int strategy = ManagerDefaultScale;
		String effective_status;
		Vector<String> blocked_by;
	};

	Vector<OpenTaskRow> rows;
	const Vector<Project>& projects = store.Projects();
	for(int project_order = 0; project_order < projects.GetCount(); project_order++) {
		const Project& project = projects[project_order];
		Vector<const Task*> tasks = store.TasksFor(project.slug);
		for(const Task* task : tasks) {
			String stored_status = task->status.IsEmpty() ? String("open") : task->status;
			if(!all && stored_status == "done")
				continue;
			OpenTaskRow& row = rows.Add();
			row.project = &project;
			row.task = task;
			row.project_order = project_order;
			row.score = ManagerPriorityScore(project, *task);
			row.urgency = ManagerEffectiveScale(task->urgency);
			row.strategy = ManagerEffectiveScale(project.strategy);
			row.effective_status = stored_status;
			if(stored_status != "done") {
				for(const Task* predecessor : tasks)
					if(predecessor->seq != task->seq && predecessor->link_next_task == task->seq &&
					   (predecessor->status.IsEmpty() || predecessor->status != "done"))
						row.blocked_by.Add(project.slug + ":" + AsString(predecessor->seq));
				if(!row.blocked_by.IsEmpty())
					row.effective_status = "blocked";
			}
		}
	}
	Sort(rows, [](const OpenTaskRow& a, const OpenTaskRow& b) {
		if(a.score != b.score) return a.score < b.score;
		if(a.project_order != b.project_order) return a.project_order < b.project_order;
		if(a.task->phase_seq != b.task->phase_seq) return a.task->phase_seq < b.task->phase_seq;
		return a.task->seq < b.task->seq;
	});

	String agent = GetEnv("AI_AGENT");
	if(agent.IsEmpty()) agent = GetEnv("AGENT");
	bool agent_mode = !agent.IsEmpty() && agent != "0" && agent != "false" && agent != "no";
	if(!pretty && !raw) raw = agent_mode;
	else if(pretty) raw = false;

	if(raw) {
		ValueArray out;
		for(const OpenTaskRow& row : rows) {
			ValueMap item;
			item.Add("project", row.project->slug);
			item.Add("phase", row.task->phase_seq);
			item.Add("seq", row.task->seq);
			item.Add("title", row.task->title);
			item.Add("status", row.effective_status);
			item.Add("participation", row.task->participation);
			item.Add("stored_status", row.task->status.IsEmpty() ? String("open") : row.task->status);
			item.Add("urgency", row.urgency);
			item.Add("strategy", row.strategy);
			item.Add("score", row.score);
			ValueArray blockers;
			for(const String& blocked_by : row.blocked_by)
				blockers.Add(blocked_by);
			item.Add("blocked_by", blockers);
			if(verbose) {
				item.Add("description", row.task->description);
				item.Add("details", row.task->details);
				item.Add("instructions", row.task->instructions);
			}
			out.Add(item);
		}
		Cout() << AsJSON(out, true) << "\n";
		return 0;
	}

	if(rows.IsEmpty()) {
		Cout() << "no open tasks across projects\n";
		return 0;
	}
	for(const OpenTaskRow& row : rows) {
		Cout() << "[" << row.task->seq << "] [" << row.effective_status << "] score=" << row.score
		       << " urgency " << ManagerScaleText(true, row.urgency) << " strategy " << ManagerScaleText(false, row.strategy) << " "
	       << row.project->slug << " phase " << row.task->phase_seq << ": " << row.task->title
	       << " [" << row.task->participation << "]";
		if(!row.blocked_by.IsEmpty()) {
			Cout() << " (blocked by ";
			for(int i = 0; i < row.blocked_by.GetCount(); i++) {
				if(i) Cout() << ", ";
				Cout() << row.blocked_by[i];
			}
			Cout() << ")";
		}
		Cout() << "\n";
		if(verbose && !row.task->description.IsEmpty())
			Cout() << "    " << row.task->description << "\n";
	}
	return 0;
}

// ============================================================================
// set
// ============================================================================

int CmdSetProject(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 3) {
		Cerr() << "usage: Manager set project <slug|title> <field> <value>\n"
		       << "fields: title, description, status, strategy\n";
		return 1;
	}
	String slug = store.ResolveProjectSlug(args[0]);
	if(slug.IsEmpty()) {
		Cerr() << "Manager: project '" << args[0] << "' not found\n";
		return 1;
	}
	const Project* existing = store.FindProject(slug);
	ASSERT(existing);
	Project p = *existing;

	String field = args[1];
	String value = args[2];

	if(field == "title") {
		// title rename does NOT rename the slug/directory — slug is the identity
		p.title = value;
	}
	else if(field == "description") p.description = value;
	else if(field == "status")      p.status = value;
	else if(field == "strategy") {
		int n = ScanInt(value);
		if(n < 0 || n > 5) { Cerr() << "Manager: strategy must be 1-5 (0 clears)\n"; return 1; }
		p.strategy = n;
		p.strategy_note = args.GetCount() >= 4 ? args[3] : String();
	}
	else {
		Cerr() << "Manager: unknown project field '" << field << "'\n";
		return 1;
	}

	if(!store.SaveProject(p)) return 1;
	Cout() << "project " << slug << ": " << field << " = " << value << "\n";
	return 0;
}

int CmdSetPhase(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 4) {
		Cerr() << "usage: Manager set phase <project> <idx|title> <field> <value>\n"
		       << "fields: title, description, status\n";
		return 1;
	}
	String project_slug = store.ResolveProjectSlug(args[0]);
	if(project_slug.IsEmpty()) {
		Cerr() << "Manager: project '" << args[0] << "' not found\n";
		return 1;
	}
	int seq = ResolvePhaseSeq(store, project_slug, args[1]);
	if(seq <= 0) {
		Cerr() << "Manager: phase '" << args[1] << "' not found in project " << project_slug << "\n";
		return 1;
	}
	const Phase* existing = store.FindPhase(project_slug, seq);
	ASSERT(existing);
	Phase p = *existing;

	String field = args[2];
	String value = args[3];

	if(field == "title")            { p.title = value; p.slug = ManagerSlugify(value); }
	else if(field == "description") p.description = value;
	else if(field == "status")      p.status = value;
	else {
		Cerr() << "Manager: unknown phase field '" << field << "'\n";
		return 1;
	}

	if(!store.SavePhase(p)) return 1;
	Cout() << "phase " << seq << " in " << project_slug << ": " << field << " = " << value << "\n";
	return 0;
}

int CmdSetTask(ManagerStore& store, const Vector<String>& args, bool quiet) {
	if(args.GetCount() < 5) {
		Cerr() << "usage: Manager set task <project> <phase> <idx|title> <field> <value>\n"
		       << "fields: title, description, details, instructions, result, status,\n"
	       << "        link-next-task, phase, urgency, participation\n";
		return 1;
	}
	String project_slug = store.ResolveProjectSlug(args[0]);
	if(project_slug.IsEmpty()) {
		Cerr() << "Manager: project '" << args[0] << "' not found\n";
		return 1;
	}
	int phase_seq = ResolvePhaseSeq(store, project_slug, args[1]);
	if(phase_seq <= 0) {
		Cerr() << "Manager: phase '" << args[1] << "' not found in project " << project_slug << "\n";
		return 1;
	}
	int seq = ResolveTaskSeq(store, project_slug, args[2]);
	if(seq <= 0) {
		Cerr() << "Manager: task '" << args[2] << "' not found in project " << project_slug << "\n";
		return 1;
	}
	const Task* existing = store.FindTask(project_slug, seq);
	ASSERT(existing);
	if(existing->phase_seq != phase_seq) {
		Cerr() << "Manager: task " << seq << " is in phase " << existing->phase_seq
		       << ", not phase " << phase_seq << "\n";
		return 1;
	}
	Task t = *existing;

	String field = args[3];
	String value = args[4];

	if(field == "title")            { t.title = value; t.slug = ManagerSlugify(value); }
	else if(field == "description") t.description = value;
	else if(field == "details")     t.details = value;
	else if(field == "instructions") t.instructions = value;
	else if(field == "result")      t.result = value;
	else if(field == "status")      t.status = value;
	else if(field == "participation") {
		if(!IsValidTaskParticipation(value)) {
			Cerr() << "Manager: participation must be agent-doable, human-operator-required, or human-only\n";
			return 1;
		}
		t.participation = value;
	}
	else if(field == "urgency") {
			int n = ScanInt(value);
			if(n < 0 || n > 5) { Cerr() << "Manager: urgency must be 1-5 (0 clears)\n"; return 1; }
			t.urgency = n;
			t.urgency_note = args.GetCount() >= 6 ? args[5] : String();
		}
	else if(field == "link-next-task") {
		int n = ScanInt(value);
		if(n < 0) { Cerr() << "Manager: link-next-task must be a non-negative seq (0 = clear)\n"; return 1; }
		t.link_next_task = n;
	}
	else if(field == "phase") {
		int n = ResolvePhaseSeq(store, project_slug, value);
		if(n <= 0) { Cerr() << "Manager: phase '" << value << "' not found in " << project_slug << "\n"; return 1; }
		t.phase_seq = n;
	}
	else {
		Cerr() << "Manager: unknown task field '" << field << "'\n";
		return 1;
	}

	if(!store.SaveTask(t) || !store.LoadAll()) return 1;
	if(!quiet)
		Cout() << "task " << seq << " in " << project_slug << "/" << phase_seq
		       << ": " << field << " = " << value << "\n";
	return 0;
}

// ============================================================================
// print — full single-item inspection
// Unlike list, print shows every field so a missing value is visible.
// Field names match the set-grammar names so output greps 1:1 with set keys.
// ============================================================================

namespace {

String OrEmpty(const String& s) { return s.IsEmpty() ? String("(empty)") : s; }

// Full single-task dump shared by `print task` and `next task`.
void PrintTaskFull(const Task& t) {
	Cout() << "task " << t.project << "/" << t.phase_seq << "/" << t.seq << "\n";
	Cout() << "  title: " << t.title << "\n";
	Cout() << "  status: " << OrEmpty(t.status) << "\n";
	Cout() << "  description: " << OrEmpty(t.description) << "\n";
	Cout() << "  details: " << OrEmpty(t.details) << "\n";
	Cout() << "  instructions: " << OrEmpty(t.instructions) << "\n";
	Cout() << "  result: " << OrEmpty(t.result) << "\n";
	Cout() << "  participation: " << t.participation << "\n";
	Cout() << "  link-next-task: " << (t.link_next_task > 0 ? AsString(t.link_next_task) : String("none")) << "\n";
	Cout() << "  phase: " << t.phase_seq << "\n";
}

} // namespace

int CmdPrintProject(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 1) {
		Cerr() << "usage: Manager print project <slug|title>\n";
		return 1;
	}
	String slug = store.ResolveProjectSlug(args[0]);
	if(slug.IsEmpty()) {
		Cerr() << "Manager: project '" << args[0] << "' not found\n";
		return 1;
	}
	const Project* p = store.FindProject(slug);
	ASSERT(p);
	Cout() << "project " << p->slug << "\n";
	Cout() << "  title: " << p->title << "\n";
	Cout() << "  status: " << OrEmpty(p->status) << "\n";
	Cout() << "  description: " << OrEmpty(p->description) << "\n";
	return 0;
}

int CmdPrintPhase(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 2) {
		Cerr() << "usage: Manager print phase <project> <idx|title>\n";
		return 1;
	}
	String project_slug = store.ResolveProjectSlug(args[0]);
	if(project_slug.IsEmpty()) {
		Cerr() << "Manager: project '" << args[0] << "' not found\n";
		return 1;
	}
	int seq = ResolvePhaseSeq(store, project_slug, args[1]);
	if(seq <= 0) {
		Cerr() << "Manager: phase '" << args[1] << "' not found in project " << project_slug << "\n";
		return 1;
	}
	const Phase* p = store.FindPhase(project_slug, seq);
	ASSERT(p);
	Cout() << "phase " << project_slug << "/" << p->seq << "\n";
	Cout() << "  title: " << p->title << "\n";
	Cout() << "  status: " << OrEmpty(p->status) << "\n";
	Cout() << "  description: " << OrEmpty(p->description) << "\n";
	return 0;
}

int CmdPrintTask(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 3) {
		Cerr() << "usage: Manager print task <project> <phase> <idx|title>\n";
		return 1;
	}
	String project_slug = store.ResolveProjectSlug(args[0]);
	if(project_slug.IsEmpty()) {
		Cerr() << "Manager: project '" << args[0] << "' not found\n";
		return 1;
	}
	int phase_seq = ResolvePhaseSeq(store, project_slug, args[1]);
	if(phase_seq <= 0) {
		Cerr() << "Manager: phase '" << args[1] << "' not found in project " << project_slug << "\n";
		return 1;
	}
	int seq = ResolveTaskSeq(store, project_slug, args[2]);
	if(seq <= 0) {
		Cerr() << "Manager: task '" << args[2] << "' not found in project " << project_slug << "\n";
		return 1;
	}
	const Task* t = store.FindTask(project_slug, seq);
	ASSERT(t);
	if(t->phase_seq != phase_seq) {
		Cerr() << "Manager: task " << seq << " is in phase " << t->phase_seq
		       << ", not phase " << phase_seq << "\n";
		return 1;
	}
	PrintTaskFull(*t);
	return 0;
}

int CmdNextTask(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 1) {
		Cerr() << "usage: Manager next task <project>\n"
		       << "prints the first task with status 'open' (phases and tasks in seq\n"
		       << "order) in the same format as 'print task'. Exits 2 when the\n"
		       << "queue is empty so worker scripts can branch without parsing.\n";
		return 1;
	}
	String project_slug = store.ResolveProjectSlug(args[0]);
	if(project_slug.IsEmpty()) {
		Cerr() << "Manager: project '" << args[0] << "' not found\n";
		return 1;
	}
	Vector<const Phase*> phases = store.PhasesFor(project_slug);
	for(const Phase* ph : phases) {
		Vector<const Task*> tasks = store.TasksForPhase(project_slug, ph->seq);
		for(const Task* t : tasks) {
			if(t->status == "open") {
				PrintTaskFull(*t);
				return 0;
			}
		}
	}
	Cout() << "no open tasks in project " << project_slug << "\n";
	return 2;
}

END_UPP_NAMESPACE
