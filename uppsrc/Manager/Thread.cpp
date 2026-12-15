#include "Manager.h"

NAMESPACE_UPP

namespace {
struct ThreadRecord {
 String name, context_files, next_moves, done, task_tree, blockers, decisions, verification, questions, references;
 void Jsonize(JsonIO& j) {
  j("name", name)("context_files", context_files)("next_moves", next_moves)
   ("done", done)("task_tree", task_tree)("blockers", blockers)("decisions", decisions)
   ("verification", verification)("questions", questions)("references", references);
 }
 String* Field(const String& key) {
  if(key == "context-files") return &context_files;
  if(key == "next-moves") return &next_moves;
  if(key == "done") return &done;
  if(key == "task-tree") return &task_tree;
  if(key == "blockers") return &blockers;
  if(key == "decisions") return &decisions;
  if(key == "verification") return &verification;
  if(key == "questions") return &questions;
  if(key == "references") return &references;
  return nullptr;
 }
};
String ThreadFileName(const String& name) {
 static const char hex[] = "0123456789abcdef";
 String out;
 for(int i = 0; i < name.GetCount(); i++) { byte c = (byte)name[i]; out.Cat(hex[c >> 4]); out.Cat(hex[c & 15]); }
 return out + ".json";
}
}

int CmdThread(ManagerStore& store, const Vector<String>& args) {
 if(args.GetCount() < 2) { Cerr() << "usage: Manager thread {add|list|show|get|set|delete} <org/repo> [name] [field] [text]\n"; return 1; }
 String action = args[0], project = store.ResolveProjectSlug(args[1]);
 if(project.IsEmpty()) { Cerr() << "Manager: project not found: " << args[1] << "\n"; return 1; }
 String dir = AppendFileName(store.ProjectDataDir(project), "threads");
 if(action == "list" && args.GetCount() == 2) {
  Vector<String> names;
  FindFile ff(AppendFileName(dir, "*.json"));
  while(ff) {
   if(ff.IsFile()) { ThreadRecord r; if(!LoadFromJson(r, LoadFile(ff.GetPath()))) { Cerr() << "Manager: invalid thread: " << ff.GetPath() << "\n"; return 1; } names.Add(r.name); }
   ff.Next();
  }
  Sort(names); for(const String& n : names) Cout() << n << "\n"; return 0;
 }
 int expected = action == "set" ? 5 : action == "get" ? 4 : 3;
 if((action != "add" && action != "show" && action != "get" && action != "set" && action != "delete") || args.GetCount() != expected || args[2].IsEmpty()) { Cerr() << "Manager: invalid thread command; see Manager --help\n"; return 1; }
 String path = AppendFileName(dir, ThreadFileName(args[2]));
 bool exists = FileExists(path);
 if(action == "add") {
  if(exists) { Cerr() << "Manager: thread already exists\n"; return 1; }
  ThreadRecord r; r.name = args[2];
  if(!RealizeDirectory(dir) || !StoreAsJsonFile(r, path, true)) { Cerr() << "Manager: cannot write " << path << "\n"; return 1; }
  return 0;
 }
 if(!exists) { Cerr() << "Manager: thread not found: " << args[2] << "\n"; return 1; }
 if(action == "delete") { if(!FileDelete(path)) { Cerr() << "Manager: cannot delete " << path << "\n"; return 1; } return 0; }
 ThreadRecord r;
 if(!LoadFromJson(r, LoadFile(path)) || r.name != args[2]) { Cerr() << "Manager: invalid thread: " << path << "\n"; return 1; }
 if(action == "show") {
  Cout() << "thread: " << r.name << "\n";
  const char* fields[] = {"context-files", "next-moves", "done", "task-tree", "blockers", "decisions", "verification", "questions", "references"};
  for(const char* field : fields) Cout() << "\n" << field << ":\n" << *r.Field(field) << "\n";
  return 0;
 }
 String* field = r.Field(args[3]);
 if(!field) { Cerr() << "Manager: unknown thread field: " << args[3] << "\n"; return 1; }
 if(action == "get") { Cout() << *field; return 0; }
 *field = args[4];
 if(!StoreAsJsonFile(r, path, true)) { Cerr() << "Manager: cannot write " << path << "\n"; return 1; }
 return 0;
}

void ShowTutorial() {
 Cout() << "Manager tutorial\n\n"
  << "Check Plans roots with: Manager config get roots\n"
  << "Projects use org/repo identifiers; personal repos use personal/repo.\n"
  << "New projects default private; explicitly mark public projects.\n"
  << "  Manager add project OuluBSD/Orchestrator visibility public\n"
  << "Git commands require --visibility private|public to select one Plans root.\n"
  << "  Manager add project personal/Example\n"
  << "\n"
  << "DEFAULT IMPLEMENTATION WORKFLOW: plan in Manager before touching code.\n"
  << "A design may be worked out in conversation, but once the user authorizes\n"
  << "implementation, the first implementation action is to record the work\n"
  << "in Manager. This applies even when the implementing agent created the plan.\n"
  << "Every concrete implementation must have a mgr task in its owning project\n"
  << "before code edits or target build/test commands. For cross-repo work, make\n"
  << "tasks in each owning project and link them from an Orchestrator todo. Record\n"
  << "reusable shared context in project memory and reference it from task instructions.\n"
  << "If the user asked for planning only, do not implement until authorized.\n"
  << "\n"
  << "Before coding:\n"
  << "  1. Inspect the target project's existing tasks, memory, issues and roadmap.\n"
  << "  2. Always create/update an actionable mgr task in its owning project, with\n"
  << "     outcomes, acceptance criteria, files and verification steps.\n"
  << "  3. Save reusable project-wide decisions/conventions in named memory and\n"
  << "     reference that memory from task instructions instead of duplicating it.\n"
  << "  4. For cross-repository coordination, create Orchestrator todos linked to\n"
  << "     the real target tasks; add text, dependencies and priority as needed.\n"
  << "     Do not duplicate implementation tasks in Orchestrator.\n"
  << "After recording the plan, activate the work item, implement it, then update\n"
  << "status, result, verification and handoff notes before marking it done.\n"
  << "\n"
  << "Planning record example (replace IDs with the actual project/task):\n"
  << "  Manager memory add personal/Example 'Architecture' 'Shared decision'\n"
  << "  Manager add phase personal/Example 'Foundation'\n"
  << "  Manager add task personal/Example 1 'Implement feature' instructions 'See memory: Architecture'\n"
  << "  Manager add project personal/Orchestrator description 'Private coordination'\n"
  << "  Manager todo add personal/Orchestrator --task personal/Example/1/1 --text 'Coordinate implementation'\n"
  << "  Manager todo activate personal/Orchestrator 1\n\n"
  << "Shared context belongs in the project description or named memory:\n"
  << "  Manager memory add personal/Example 'Conventions' 'Shared context'\n"
  << "  Manager memory list personal/Example\n"
  << "Use memory get to read it and refer to its name in task instructions.\n\n"
  << "Organize work into phases and tasks, with instructions and results:\n"
  << "  Manager add phase personal/Example 'Foundation'\n"
  << "  Manager add task personal/Example 1 'First task' instructions 'See memory: Conventions'\n"
  << "  Manager set task personal/Example 1 1 result 'Completed; checks passed'\n"
  << "  Manager set task personal/Example 1 1 status done\n"
  << "Task lists hide done by default; use --all and --status open,blocked as needed.\n"
  << "Use --search text, --group-by phase, and --verbose for more context.\n"
  << "AI_AGENT=1 selects JSON with project/count metadata; use --raw or --pretty to override.\n"
  << "Inspect with list, print and next task. Roadmap versions link tasks:\n"
  << "  Manager roadmap add personal/Example 1.0.0\n"
  << "  Manager roadmap link personal/Example 1.0.0 1\n"
  << "  Manager roadmap show personal/Example 1.0.0\n\n"
  << "Issues track problems and work items with task and commit links:\n"
  << "  Manager issue add personal/Example 'Crash on start' 'After update'\n"
  << "  Manager issue link personal/Example 1 task 1\n"
  << "  Manager issue link personal/Example 1 commit abc1234\n"
  << "  Manager issue show personal/Example 1\n"
  << "  Manager issue set personal/Example 1 status resolved\n\n"
  << "Threads hold a continuing handoff for a named agent or work stream:\n"
  << "  Manager thread add personal/Example planner\n"
  << "  Manager thread set personal/Example planner context-files 'src/main.cpp'\n"
  << "  Manager thread set personal/Example planner next-moves 'Review the next task'\n"
  << "  Manager thread show personal/Example planner\n"
  << "  Manager thread get personal/Example planner next-moves\n"
  << "  Manager thread list personal/Example\n"
  << "  Manager thread delete personal/Example planner\n"
  << "Fields: context-files, next-moves, done, task-tree, blockers, decisions,\n"
  << "        verification, questions, references. Each is free text.\n"
  << "Set replaces one field; save handoff updates as work progresses. Include\n"
  << "task IDs and references to shared project memory where useful. Threads do\n"
  << "not automatically claim tasks or synchronize with task status.\n\n"
  << "Orchestrator projects coordinate work without duplicating target tasks.\n"
  << "Use personal/Orchestrator for private and OuluBSD/Orchestrator for public work.\n"
  << "  Manager todo add personal/Orchestrator --text 'Investigate build' --priority 2\n"
  << "  Manager todo add personal/Orchestrator --task OuluBSD/BazaarCore/5/22 --text 'Implement' --depends-on 1\n"
  << "  Manager todo list personal/Orchestrator\n"
  << "  Manager todo next personal/Orchestrator\n"
  << "  Manager todo activate personal/Orchestrator 1\n"
  << "  Manager todo note personal/Orchestrator 1 add 'Files: ...; next: ...'\n"
  << "  Manager todo done personal/Orchestrator 1\n"
  << "Cross-project gate: Manager todo dependency personal/Orchestrator 13 add OuluBSD/Orchestrator/2\n"
  << "Todo dependencies must be done first; next uses lowest priority, unset last, ID tie-break.\n"
  << "Private todos may depend on public or private projects; public todos only on public projects.\n"
  << "Dependency cycles are checked across linked projects.\n"
  << "If another host lacks a referenced Plans root, list/next keeps that todo blocked; validate reports it.\n"
  << "list and next share a persistent, automatically rebuilt order cache in todos/order.json.\n"
  << "Multiple todos may be active; always address appended notes by item ID.\n"
  << "PUBLIC DATA: todo text, task refs and notes in a public Plans root are public\n"
  << "after commit/push. Never include secrets, private paths/projects or private refs.\n\n"
  << "Commit plan data with: Manager git commit. It stages all changes in the\n"
  << "selected root and generates the commit message from the diff; git pull\n"
  << "and git push also require --visibility private|public. Committing includes\n"
  << "root, including updates made by other agents.\n";
}
END_UPP_NAMESPACE
