#include "Manager.h"
#include <cstdio>
#ifdef PLATFORM_WIN32
#include <windows.h>
#endif

NAMESPACE_UPP

namespace {

struct TodoNote : Moveable<TodoNote> {
	Time timestamp;
	String text;
	void Jsonize(JsonIO& json) { json("timestamp", timestamp)("text", text); }
};

struct TodoItem : Moveable<TodoItem> {
	int seq = 0;
	String project;
	String task_ref;
	String text;
	bool has_priority = false;
	int priority = 0;
	Vector<int> dependencies;
	Vector<String> external_dependencies; // canonical org/repo/todo-id references
	String state = "open";
	String source_group;
	String source_task;
	Vector<TodoNote> notes;

	TodoItem() {}
	TodoItem(const TodoItem& o) { *this = o; }
	void operator=(const TodoItem& o) {
		seq = o.seq;
		project = o.project;
		task_ref = o.task_ref;
		text = o.text;
		has_priority = o.has_priority;
		priority = o.priority;
		dependencies <<= o.dependencies;
		external_dependencies <<= o.external_dependencies;
		state = o.state;
		source_group = o.source_group;
		source_task = o.source_task;
		notes <<= o.notes;
	}
	void Jsonize(JsonIO& json) {
		json("seq", seq)("project", project)("task_ref", task_ref)("text", text)
		    ("has_priority", has_priority)("priority", priority)("dependencies", dependencies)
		    ("external_dependencies", external_dependencies)
		    ("state", state)("source_group", source_group)("source_task", source_task)("notes", notes);
	}
};

struct TodoOrderCache {
	int version = 0;
	String signature;
	String checksum;
	Vector<int> ordered_ids;
	void Jsonize(JsonIO& json) { json("version", version)("signature", signature)("checksum", checksum)("ordered_ids", ordered_ids); }
};

String TodoDir(ManagerStore& store, const String& project) {
	return AppendFileName(store.ProjectDataDir(project), "todos");
}

String TodoPath(ManagerStore& store, const TodoItem& item) {
	return AppendFileName(TodoDir(store, item.project), ManagerStore::FileNameFor(item.seq, ManagerSlugify(item.text.IsEmpty() ? item.task_ref : item.text)));
}

int FindTodo(const Vector<TodoItem>& items, int seq) {
	for(int i = 0; i < items.GetCount(); i++)
		if(items[i].seq == seq) return i;
	return -1;
}

int NextTodoSeq(const Vector<TodoItem>& items) {
	int max_seq = 0;
	for(const TodoItem& item : items)
		if(item.seq > max_seq) max_seq = item.seq;
	return max_seq + 1;
}

Vector<TodoItem> LoadTodos(ManagerStore& store, const String& project, bool& ok) {
	Vector<TodoItem> items;
	ok = true;
	String dir = TodoDir(store, project);
	if(!DirectoryExists(dir)) return items;
	FindFile ff(AppendFileName(dir, "*.json"));
	while(ff) {
		if(ff.IsFile() && ff.GetName() != "order.json") {
			TodoItem item;
			if(!LoadFromJson(item, LoadFile(ff.GetPath())) || item.seq <= 0) {
				Cerr() << "Manager: invalid todo item: " << ff.GetPath() << "\n";
				ok = false;
				return items;
			}
			item.project = project;
			items.Add(pick(item));
		}
		ff.Next();
	}
	Sort(items, [](const TodoItem& a, const TodoItem& b) { return a.seq < b.seq; });
	return items;
}

bool SaveTodo(ManagerStore& store, const TodoItem& item) {
	String dir = TodoDir(store, item.project);
	if(!RealizeDirectory(dir)) return false;
	String path = TodoPath(store, item);
	FindFile ff(AppendFileName(dir, Format("%03d-*.json", item.seq)));
	while(ff) {
		if(ff.IsFile() && ff.GetPath() != path && !FileDelete(ff.GetPath())) return false;
		ff.Next();
	}
	return StoreAsJsonFile(item, path, true);
}

bool ParseIntValue(const String& text, int& value) {
	if(text.IsEmpty()) return false;
	int i = text[0] == '-' ? 1 : 0;
	if(i == text.GetCount()) return false;
	for(; i < text.GetCount(); i++)
		if(text[i] < '0' || text[i] > '9') return false;
	value = ScanInt(text);
	return true;
}

bool ParseDependencyReference(const String& reference, const String& owner_project,
	                          String& target_project, int& target_id) {
	if(reference.Find('/') < 0) {
		if(!ParseIntValue(reference, target_id) || target_id <= 0) return false;
		target_project = owner_project;
		return true;
	}
	Vector<String> parts = Split(reference, '/');
	if(parts.GetCount() != 3 || parts[0].IsEmpty() || parts[1].IsEmpty() ||
	   !ParseIntValue(parts[2], target_id) || target_id <= 0) return false;
	target_project = parts[0] + "/" + parts[1];
	return true;
}

String CanonicalTodoReference(const String& project, int seq) {
	return project + "/" + AsString(seq);
}

bool CheckDependencyVisibility(ManagerStore& store, const String& owner_project,
	                           const String& target_project, String& error) {
	if(!store.FindProject(target_project)) {
		error = "dependency project not found: " + target_project;
		return false;
	}
	if(store.ProjectVisibility(owner_project) == "public" && store.ProjectVisibility(target_project) != "public") {
		error = "public todo lists may only depend on projects explicitly marked public";
		return false;
	}
	return true;
}

bool LoadExternalTodo(ManagerStore& store, const String& owner_project, const String& reference,
	                  String& target_project, int& target_id, TodoItem& item, String& error) {
	if(!ParseDependencyReference(reference, owner_project, target_project, target_id)) {
		error = "invalid todo dependency reference '" + reference + "' (use <org>/<repo>/<todo-id>)";
		return false;
	}
	if(target_project == owner_project) {
		error = "same-project dependencies must use a numeric todo ID";
		return false;
	}
	if(!CheckDependencyVisibility(store, owner_project, target_project, error)) return false;
	bool ok;
	Vector<TodoItem> target_items = LoadTodos(store, target_project, ok);
	if(!ok) { error = "cannot load dependency project " + target_project; return false; }
	int index = FindTodo(target_items, target_id);
	if(index < 0) {
		error = "dependency todo not found: " + CanonicalTodoReference(target_project, target_id);
		return false;
	}
	item = target_items[index];
	return true;
}

bool TryLoadExternalTodo(ManagerStore& store, const String& owner_project, const String& reference,
	                     String& target_project, int& target_id, TodoItem& item,
	                     bool& missing, String& error) {
	missing = false;
	if(!ParseDependencyReference(reference, owner_project, target_project, target_id)) {
		error = "invalid todo dependency reference '" + reference + "' (use <org>/<repo>/<todo-id>)";
		return false;
	}
	if(target_project == owner_project) {
		error = "same-project dependencies must use a numeric todo ID";
		return false;
	}
	if(!store.FindProject(target_project)) {
		if(store.ProjectVisibility(owner_project) == "public") {
			error = "public todo cannot depend on a project whose visibility is unknown";
			return false;
		}
		missing = true;
		return true;
	}
	if(!CheckDependencyVisibility(store, owner_project, target_project, error)) return false;
	bool ok;
	Vector<TodoItem> target_items = LoadTodos(store, target_project, ok);
	if(!ok) { error = "cannot load dependency project " + target_project; return false; }
	int index = FindTodo(target_items, target_id);
	if(index < 0) {
		missing = true;
		return true;
	}
	item = target_items[index];
	return true;
}

bool ValidateTaskReference(ManagerStore& store, const String& owner_project, const String& ref, bool write_error) {
	Vector<String> parts = Split(ref, '/');
	if(parts.GetCount() != 4 || parts[0].IsEmpty() || parts[1].IsEmpty()) {
		if(write_error) Cerr() << "Manager: task reference must be <org>/<repo>/<phase-seq>/<task-seq>\n";
		return false;
	}
	int phase_seq, task_seq;
	if(!ParseIntValue(parts[2], phase_seq) || !ParseIntValue(parts[3], task_seq) || phase_seq <= 0 || task_seq <= 0) {
		if(write_error) Cerr() << "Manager: task reference phase and task IDs must be positive integers\n";
		return false;
	}
	String target_project = parts[0] + "/" + parts[1];
	if(!store.FindProject(target_project)) {
		if(write_error) Cerr() << "Manager: task reference project not found: " << target_project << "\n";
		return false;
	}
	const Task* task = store.FindTask(target_project, task_seq);
	if(!task || task->phase_seq != phase_seq) {
		if(write_error) Cerr() << "Manager: task reference does not resolve: " << ref << "\n";
		return false;
	}
	if(store.ProjectVisibility(owner_project) == "public" && store.ProjectVisibility(target_project) != "public") {
		if(write_error) Cerr() << "Manager: public todo lists may only reference projects explicitly marked public\n";
		return false;
	}
	return true;
}

bool ValidateLocalGraph(const Vector<TodoItem>& items, String& error) {
	for(int i = 0; i < items.GetCount(); i++) {
		if(items[i].seq <= 0) {
			error = "todo IDs must be positive";
			return false;
		}
		for(int j = i + 1; j < items.GetCount(); j++)
			if(items[i].seq == items[j].seq) {
				error = Format("duplicate todo ID %d", items[i].seq);
				return false;
			}
	}
	Vector<int> state;
	state.SetCount(items.GetCount(), 0);
	Vector<int> stack;
	auto visit = [&](auto&& self, int i) -> bool {
		state[i] = 1;
		stack.Add(items[i].seq);
		for(int dep : items[i].dependencies) {
			int j = FindTodo(items, dep);
			if(j < 0) {
				error = Format("todo %d depends on missing todo %d", items[i].seq, dep);
				return false;
			}
			if(state[j] == 1) {
				String cycle;
				int start = FindIndex(stack, dep);
				for(int k = max(0, start); k < stack.GetCount(); k++) {
					if(!cycle.IsEmpty()) cycle << " -> ";
					cycle << stack[k];
				}
				cycle << " -> " << dep;
				error = "dependency cycle: " + cycle;
				return false;
			}
			if(state[j] == 0 && !self(self, j)) return false;
		}
		stack.Drop();
		state[i] = 2;
		return true;
	};
	for(int i = 0; i < items.GetCount(); i++)
		if(state[i] == 0 && !visit(visit, i)) return false;
	return true;
}

struct TodoProjectSnapshot : Moveable<TodoProjectSnapshot> {
	String project;
	Vector<TodoItem> items;
};

int FindSnapshot(const Vector<TodoProjectSnapshot>& snapshots, const String& project) {
	for(int i = 0; i < snapshots.GetCount(); i++)
		if(snapshots[i].project == project) return i;
	return -1;
}

bool ValidateTodoGraph(ManagerStore& store, const String& project,
	                   const Vector<TodoItem>& items, String& error,
	                   Vector<String>* unresolved = nullptr) {
	if(!ValidateLocalGraph(items, error)) return false;
	Vector<TodoProjectSnapshot> snapshots;
	TodoProjectSnapshot root;
	root.project = project;
	for(const TodoItem& item : items) root.items.Add(item);
	snapshots.Add(pick(root));
	Vector<String> visiting, visited;

	auto visit = [&](auto&& self, const String& current_project, int id) -> bool {
		String key = CanonicalTodoReference(current_project, id);
		if(FindIndex(visited, key) >= 0) return true;
		int cycle_start = FindIndex(visiting, key);
		if(cycle_start >= 0) {
			String cycle;
			for(int i = cycle_start; i < visiting.GetCount(); i++) {
				if(!cycle.IsEmpty()) cycle << " -> ";
				cycle << visiting[i];
			}
			cycle << " -> " << key;
			error = "dependency cycle: " + cycle;
			return false;
		}

		int snapshot_index = FindSnapshot(snapshots, current_project);
		if(snapshot_index < 0) {
			if(!store.FindProject(current_project)) {
				error = "dependency project not found: " + current_project;
				return false;
			}
			bool ok;
			Vector<TodoItem> loaded = LoadTodos(store, current_project, ok);
			if(!ok) { error = "cannot load dependency project " + current_project; return false; }
			if(!ValidateLocalGraph(loaded, error)) return false;
			TodoProjectSnapshot next;
			next.project = current_project;
			for(const TodoItem& item : loaded) next.items.Add(item);
			snapshots.Add(pick(next));
			snapshot_index = snapshots.GetCount() - 1;
		}
		int item_index = FindTodo(snapshots[snapshot_index].items, id);
		if(item_index < 0) {
			error = "dependency todo not found: " + key;
			return false;
		}
		TodoItem item = snapshots[snapshot_index].items[item_index];
		visiting.Add(key);
		for(int dep : item.dependencies)
			if(!self(self, current_project, dep)) return false;
		for(const String& reference : item.external_dependencies) {
			String target_project;
			int target_id;
			TodoItem target;
			bool missing;
			if(!TryLoadExternalTodo(store, current_project, reference, target_project, target_id,
			                        target, missing, error)) return false;
			if(missing) {
				if(unresolved) unresolved->Add(key + " -> " + reference);
				continue;
			}
			if(!self(self, target_project, target_id)) return false;
		}
		visiting.Drop();
		visited.Add(key);
		return true;
	};

	for(const TodoItem& item : items)
		if(!visit(visit, project, item.seq)) return false;
	return true;
}

bool ExternalDependenciesDone(ManagerStore& store, const String& project, const TodoItem& item) {
	for(const String& reference : item.external_dependencies) {
		String dep_project;
		int dep_id;
		String error;
		TodoItem external;
		bool missing;
		if(!TryLoadExternalTodo(store, project, reference, dep_project, dep_id, external, missing, error) ||
		   missing || external.state != "done") return false;
	}
	return true;
}

bool DependenciesDone(ManagerStore& store, const String& project,
	                  const Vector<TodoItem>& items, const TodoItem& item) {
	for(int dep : item.dependencies) {
		int i = FindTodo(items, dep);
		if(i < 0 || items[i].state != "done") return false;
	}
	return ExternalDependenciesDone(store, project, item);
}

bool BeforeTodo(const TodoItem& a, const TodoItem& b) {
	if(a.has_priority != b.has_priority) return a.has_priority;
	if(a.has_priority && a.priority != b.priority) return a.priority < b.priority;
	return a.seq < b.seq;
}

String TodoOrderSignature(ManagerStore& store, const String& project,
	                      const Vector<TodoItem>& items, String& error) {
	Vector<int> indexes;
	for(int i = 0; i < items.GetCount(); i++) indexes.Add(i);
	Sort(indexes, [&](int a, int b) { return items[a].seq < items[b].seq; });
	String signature;
	for(int i : indexes) {
		const TodoItem& item = items[i];
		signature << item.seq << ':' << item.state.GetCount() << ':' << item.state << ':'
		          << (item.has_priority ? 1 : 0) << ':' << item.priority << ':';
		Vector<int> deps = clone(item.dependencies);
		Sort(deps);
		for(int dep : deps) signature << dep << ',';
		Vector<String> external = clone(item.external_dependencies);
		Sort(external);
		for(const String& reference : external) {
			String target_project;
			int target_id;
			TodoItem target;
			bool missing;
			if(!TryLoadExternalTodo(store, project, reference, target_project, target_id,
			                        target, missing, error)) return String();
			String state = missing ? String("unavailable") : target.state;
			signature << "x" << reference.GetCount() << ':' << reference << ':'
			          << state.GetCount() << ':' << state << ';';
		}
		signature << '|';
	}
	return signature;
}

String TodoOrderChecksum(const String& signature, const Vector<int>& order) {
	String data = signature;
	for(int id : order) data << '#' << id;
	return AsString(data.GetHashValue());
}

bool CacheOrderIsValid(const TodoOrderCache& cache, const Vector<TodoItem>& items,
                       const String& signature) {
	if(cache.version != 1 || cache.signature != signature || cache.ordered_ids.GetCount() != items.GetCount() ||
	   cache.checksum != TodoOrderChecksum(signature, cache.ordered_ids)) return false;
	Vector<int> positions;
	for(int i = 0; i < items.GetCount(); i++) positions.Add(-1);
	for(int i = 0; i < cache.ordered_ids.GetCount(); i++) {
		int item_index = FindTodo(items, cache.ordered_ids[i]);
		if(item_index < 0 || FindIndex(cache.ordered_ids, cache.ordered_ids[i]) != i) return false;
		positions[item_index] = i;
	}
	for(int i = 0; i < items.GetCount(); i++) {
		for(int dep : items[i].dependencies) {
			int dep_index = FindTodo(items, dep);
			if(dep_index < 0 || positions[dep_index] >= positions[i]) return false;
		}
	}
	return true;
}

bool WriteTodoOrderCache(ManagerStore& store, const String& project, const TodoOrderCache& cache) {
	String path = AppendFileName(TodoDir(store, project), "order.json");
	String temp = path + "." + AsString(Uuid::Create()) + ".tmp";
	if(!RealizeDirectory(TodoDir(store, project))) return false;
	if(!StoreAsJsonFile(cache, temp, true)) return false;
	bool renamed;
#ifdef PLATFORM_WIN32
	renamed = MoveFileExA(temp.Begin(), path.Begin(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
#else
	renamed = std::rename(temp.Begin(), path.Begin()) == 0;
#endif
	if(!renamed) {
		FileDelete(temp);
		return false;
	}
	return true;
}

bool GetTodoOrder(ManagerStore& store, const String& project, const Vector<TodoItem>& items,
                  Vector<int>& order, String& error) {
	if(!ValidateTodoGraph(store, project, items, error)) return false;
	String signature = TodoOrderSignature(store, project, items, error);
	if(!error.IsEmpty()) return false;
	String cache_path = AppendFileName(TodoDir(store, project), "order.json");
	if(FileExists(cache_path)) {
		TodoOrderCache cached;
		if(LoadFromJson(cached, LoadFile(cache_path)) && CacheOrderIsValid(cached, items, signature)) {
			order <<= cached.ordered_ids;
			return true;
		}
	}

	Vector<int> indegree;
	Vector<Vector<int>> dependents;
	indegree.SetCount(items.GetCount(), 0);
	dependents.SetCount(items.GetCount());
	for(int i = 0; i < items.GetCount(); i++) {
		for(int dep : items[i].dependencies) {
			int dependency = FindTodo(items, dep);
			if(dependency < 0) {
				error = Format("todo %d depends on missing todo %d", items[i].seq, dep);
				return false;
			}
			indegree[i]++;
			dependents[dependency].Add(i);
		}
	}

	Vector<int> ready;
	for(int i = 0; i < items.GetCount(); i++)
		if(indegree[i] == 0) ready.Add(i);
	Vector<int> emitted;
	while(!ready.IsEmpty()) {
		int best_ready_pos = -1;
		int best_blocked_pos = -1;
		for(int i = 0; i < ready.GetCount(); i++) {
			int item_index = ready[i];
			int& best_pos = ExternalDependenciesDone(store, project, items[item_index])
			              ? best_ready_pos : best_blocked_pos;
			if(best_pos < 0 || BeforeTodo(items[item_index], items[ready[best_pos]])) best_pos = i;
		}
		int best_pos = best_ready_pos >= 0 ? best_ready_pos : best_blocked_pos;
		int best = ready[best_pos];
		ready.Remove(best_pos);
		emitted.Add(items[best].seq);
		for(int dependent : dependents[best])
			if(--indegree[dependent] == 0) ready.Add(dependent);
	}
	if(emitted.GetCount() != items.GetCount()) {
		error = "cannot sort todo dependency graph";
		return false;
	}

	TodoOrderCache cache;
	cache.version = 1;
	cache.signature = signature;
	cache.ordered_ids <<= emitted;
	cache.checksum = TodoOrderChecksum(signature, emitted);
	if(!WriteTodoOrderCache(store, project, cache))
		Cerr() << "Manager: warning: could not persist todo order cache at " << cache_path << "\n";
	order <<= emitted;
	return true;
}

void PrintTodo(const Vector<TodoItem>& items, const TodoItem& item, bool verbose) {
	Cout() << "todo " << item.seq << " [" << item.state << "]";
	if(item.has_priority) Cout() << " priority=" << item.priority;
	Cout() << "\n";
	if(!item.task_ref.IsEmpty()) Cout() << "    task: " << item.task_ref << "\n";
	if(!item.text.IsEmpty()) Cout() << "    text: " << item.text << "\n";
	if(!item.source_group.IsEmpty()) Cout() << "    migrated group: " << item.source_group << "\n";
	if(!item.source_task.IsEmpty()) Cout() << "    source: " << item.source_task << "\n";
	if(item.dependencies.GetCount()) {
		Cout() << "    depends on:";
		for(int dep : item.dependencies) Cout() << " " << dep;
		Cout() << "\n";
	}
	if(item.external_dependencies.GetCount()) {
		Cout() << "    depends on projects:";
		for(const String& dep : item.external_dependencies) Cout() << " " << dep;
		Cout() << "\n";
	}
	if(verbose || item.state == "active") {
		for(const TodoNote& note : item.notes)
			Cout() << "    note [" << note.timestamp << "]: " << note.text << "\n";
	}
	(void)items;
}

bool ParseAddOptions(const Vector<String>& args, int start, TodoItem& item, ManagerStore& store) {
	for(int i = start; i < args.GetCount(); i++) {
		String arg = args[i];
		if(arg == "--task" || arg == "--text" || arg == "--priority" || arg == "--depends-on" || arg == "--group" || arg == "--source") {
			if(++i >= args.GetCount()) { Cerr() << "Manager: " << arg << " requires a value\n"; return false; }
			String value = args[i];
			if(arg == "--task") item.task_ref = value;
			else if(arg == "--text") item.text = value;
			else if(arg == "--group") item.source_group = value;
			else if(arg == "--source") item.source_task = value;
			else if(arg == "--priority") {
				if(!ParseIntValue(value, item.priority)) { Cerr() << "Manager: priority must be an integer\n"; return false; }
				item.has_priority = true;
			}
			else {
				Vector<String> deps = Split(value, ',');
				for(const String& dep : deps) {
					String dep_project;
					int id;
					if(!ParseDependencyReference(dep, item.project, dep_project, id)) {
						Cerr() << "Manager: dependency must be an ID or <org>/<repo>/<todo-id>\n";
						return false;
					}
					if(dep_project == item.project) {
						if(FindIndex(item.dependencies, id) >= 0) { Cerr() << "Manager: duplicate dependency " << id << "\n"; return false; }
						item.dependencies.Add(id);
					}
					else {
						String error;
						TodoItem target;
						if(!LoadExternalTodo(store, item.project, dep, dep_project, id, target, error)) {
							Cerr() << "Manager: " << error << "\n";
							return false;
						}
						String canonical = CanonicalTodoReference(dep_project, id);
						if(FindIndex(item.external_dependencies, canonical) >= 0) { Cerr() << "Manager: duplicate dependency " << canonical << "\n"; return false; }
						item.external_dependencies.Add(canonical);
					}
				}
			}
		}
		else { Cerr() << "Manager: unknown todo option " << arg << "\n"; return false; }
	}
	if(item.text.IsEmpty() && item.task_ref.IsEmpty()) {
		Cerr() << "Manager: todo item needs --text, --task, or both\n";
		return false;
	}
	if(!item.task_ref.IsEmpty() && !ValidateTaskReference(store, item.project, item.task_ref, true)) return false;
	return true;
}

} // namespace

int CmdTodo(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 2) {
		Cerr() << "usage: mgr todo {add|list|next|show|set|activate|done|delete|dependency|note|validate} <project> ...\n";
		return 1;
	}
	String action = args[0];
	String project = store.ResolveProjectSlug(args[1]);
	if(project.IsEmpty()) { Cerr() << "Manager: project not found: " << args[1] << "\n"; return 1; }
	bool ok;
	Vector<TodoItem> items = LoadTodos(store, project, ok);
	if(!ok) return 1;
	String graph_error;
	Vector<String> unresolved;
	if(!ValidateTodoGraph(store, project, items, graph_error, &unresolved)) { Cerr() << "Manager: " << graph_error << "\n"; return 1; }
	if((action == "list" || action == "next") && !unresolved.IsEmpty())
		for(const String& ref : unresolved) Cerr() << "Manager: unresolved external dependency (blocked): " << ref << "\n";

	if(action == "import-tasks") {
		if(args.GetCount() != 3) { Cerr() << "usage: mgr todo import-tasks <destination-project> <source-project>\n"; return 1; }
		if(!items.IsEmpty()) { Cerr() << "Manager: destination todo list must be empty before import\n"; return 1; }
		String source = store.ResolveProjectSlug(args[2]);
		if(source.IsEmpty()) { Cerr() << "Manager: source project not found: " << args[2] << "\n"; return 1; }
		Vector<const Task*> source_tasks = store.TasksFor(source);
		for(const Task* task : source_tasks) {
			TodoItem item;
			item.seq = task->seq;
			item.project = project;
			item.text = task->title;
			item.source_task = source + "/task/" + AsString(task->seq);
			const Phase* phase = store.FindPhase(source, task->phase_seq);
			if(phase) item.source_group = phase->title;
			item.state = task->status == "in-progress" ? String("active") :
			             task->status.IsEmpty() ? String("open") : task->status;
			if(item.state != "open" && item.state != "active" && item.state != "done" &&
			   item.state != "blocked" && item.state != "cancelled") item.state = "open";
			String note_text;
			auto note_field = [&](const String& label, const String& value) {
				if(value.IsEmpty()) return;
				if(!note_text.IsEmpty()) note_text << "\n\n";
				note_text << label << ":\n" << value;
			};
			note_field("Description", task->description);
			note_field("Details", task->details);
			note_field("Instructions", task->instructions);
			note_field("Previous result", task->result);
			note_text.Replace("~/SeppoPakonen/Plans/personal/Plans/attachments/", "~/SeppoPakonen/Plans/personal/Orchestrator/attachments/");
			note_text.Replace("personal/Plans/attachments/", "personal/Orchestrator/attachments/");
			note_text.Replace("personal/Plans task ", "personal/Orchestrator todo ");
			note_text.Replace("personal/Plans issue ", "personal/Orchestrator issue ");
			note_text.Replace("personal/Plans memory ", "personal/Orchestrator memory ");
			note_text << (note_text.IsEmpty() ? String() : String("\n\n"))
			          << "Imported from " << source << " task " << task->seq
			          << " (legacy status: " << task->status << ").";
			TodoNote note;
			note.timestamp = GetSysTime();
			note.text = note_text;
			item.notes.Add(pick(note));
			items.Add(pick(item));
		}
		for(const Task* task : source_tasks) {
			if(task->link_next_task <= 0) continue;
			int from = FindTodo(items, task->seq);
			int to = FindTodo(items, task->link_next_task);
			if(to >= 0) items[to].dependencies.Add(task->seq);
			else if(from >= 0) {
				TodoNote note;
				note.timestamp = GetSysTime();
				note.text = Format("Legacy link_next_task referenced missing task %d; not converted to a dependency.", task->link_next_task);
				items[from].notes.Add(pick(note));
			}
		}
		if(!ValidateTodoGraph(store, project, items, graph_error)) { Cerr() << "Manager: " << graph_error << "\n"; return 1; }
		Vector<String> saved;
		for(const TodoItem& item : items) {
			String path = TodoPath(store, item);
			if(!SaveTodo(store, item)) {
				for(const String& rollback : saved) FileDelete(rollback);
				Cerr() << "Manager: todo import failed while saving " << path << "\n";
				return 1;
			}
			saved.Add(path);
		}
		Cout() << "imported " << items.GetCount() << " tasks from " << source << " to " << project << "\n";
		return 0;
	}

	if(action == "add") {
		TodoItem item;
		item.seq = NextTodoSeq(items);
		item.project = project;
		if(!ParseAddOptions(args, 2, item, store)) return 1;
		items.Add(pick(item));
		String error;
		if(!ValidateTodoGraph(store, project, items, error)) { items.Drop(); Cerr() << "Manager: " << error << "\n"; return 1; }
		if(!SaveTodo(store, items.Top())) { Cerr() << "Manager: failed to write todo\n"; return 1; }
		Cout() << "added todo " << items.Top().seq << " to " << project << "\n";
		return 0;
	}
	if(action == "list") {
		bool include_done = false;
		for(int i = 2; i < args.GetCount(); i++)
			if(args[i] == "--all") include_done = true;
		Vector<int> order;
		if(!GetTodoOrder(store, project, items, order, graph_error)) { Cerr() << "Manager: " << graph_error << "\n"; return 1; }
		for(int id : order) {
			int i = FindTodo(items, id);
			if(items[i].state == "done" && !include_done) continue;
			Cout() << (items[i].state == "open" && DependenciesDone(store, project, items, items[i]) ? "ready " : "      ");
			PrintTodo(items, items[i], false);
		}
		return 0;
	}
	if(action == "next") {
		if(args.GetCount() != 2) { Cerr() << "usage: mgr todo next <project>\n"; return 1; }
		Vector<int> order;
		if(!GetTodoOrder(store, project, items, order, graph_error)) { Cerr() << "Manager: " << graph_error << "\n"; return 1; }
		for(int id : order) {
			int i = FindTodo(items, id);
			if(items[i].state == "open" && DependenciesDone(store, project, items, items[i])) {
				PrintTodo(items, items[i], true);
				return 0;
			}
		}
		if(items.IsEmpty() || order.IsEmpty()) {
			Cout() << "no dependency-ready open todo items in " << project << "\n";
			return 2;
		}
		Cout() << "no dependency-ready open todo items in " << project << "\n";
		return 2;
	}
	if(action == "validate") {
		Vector<int> order;
		if(!GetTodoOrder(store, project, items, order, graph_error)) { Cerr() << "Manager: " << graph_error << "\n"; return 1; }
		for(const TodoItem& item : items)
			if(!item.task_ref.IsEmpty() && !ValidateTaskReference(store, project, item.task_ref, true)) return 1;
		if(!unresolved.IsEmpty()) {
			Cout() << "todo graph has unresolved external dependencies (" << unresolved.GetCount() << "); order/next keep them blocked until the target Plans data is available\n";
			for(const String& ref : unresolved) Cout() << "  " << ref << "\n";
			return 2;
		}
		Cout() << "todo dependencies and task references valid (" << items.GetCount() << " items)\n";
		return 0;
	}

	if(args.GetCount() < 3) { Cerr() << "Manager: todo " << action << " requires an item ID\n"; return 1; }
	int seq = ScanInt(args[2]);
	int index = FindTodo(items, seq);
	if(seq <= 0 || index < 0) { Cerr() << "Manager: todo item not found: " << args[2] << "\n"; return 1; }
	TodoItem& item = items[index];
	if(action == "show") {
		if(args.GetCount() != 3) return 1;
		PrintTodo(items, item, true);
		return 0;
	}
	if(action == "activate") {
		if(args.GetCount() != 3) return 1;
		if(item.state != "open") { Cerr() << "Manager: only open todo items can be activated\n"; return 1; }
		if(!DependenciesDone(store, project, items, item)) { Cerr() << "Manager: todo dependencies must be done before activation\n"; return 1; }
		item.state = "active";
	}
	else if(action == "done") {
		if(args.GetCount() != 3) return 1;
		if(item.state != "active") { Cerr() << "Manager: only active todo items can be marked done\n"; return 1; }
		item.state = "done";
	}
	else if(action == "set") {
		if(args.GetCount() != 5) { Cerr() << "usage: mgr todo set <project> <id> {text|task|priority|state} <value>\n"; return 1; }
		String field = args[3], value = args[4];
		if(field == "text") item.text = value;
		else if(field == "task") {
			if(!value.IsEmpty() && !ValidateTaskReference(store, project, value, true)) return 1;
			item.task_ref = value;
		}
		else if(field == "priority") {
			if(value == "none") item.has_priority = false;
			else if(!ParseIntValue(value, item.priority)) { Cerr() << "Manager: priority must be an integer or none\n"; return 1; }
			else item.has_priority = true;
		}
		else if(field == "state") {
			if(value != "open" && value != "active" && value != "done" && value != "blocked" && value != "cancelled") { Cerr() << "Manager: state must be open, active, done, blocked, or cancelled\n"; return 1; }
			if(value == "active" && !DependenciesDone(store, project, items, item)) { Cerr() << "Manager: todo dependencies must be done before activation\n"; return 1; }
			if(value == "active" && item.state != "open") { Cerr() << "Manager: only open todo items can be activated\n"; return 1; }
			if(value == "done" && item.state != "active") { Cerr() << "Manager: only active todo items can be marked done\n"; return 1; }
			item.state = value;
		}
		else { Cerr() << "Manager: unknown todo field " << field << "\n"; return 1; }
		if(item.text.IsEmpty() && item.task_ref.IsEmpty()) { Cerr() << "Manager: item needs text or a task reference\n"; return 1; }
	}
	else if(action == "delete") {
		if(args.GetCount() != 3) return 1;
		String target_ref = CanonicalTodoReference(project, seq);
		for(const Project& other_project : store.Projects()) {
			bool other_ok;
			Vector<TodoItem> other_items = other_project.slug == project ? clone(items) : LoadTodos(store, other_project.slug, other_ok);
			if(other_project.slug == project) other_ok = true;
			if(!other_ok) { Cerr() << "Manager: cannot check todo references in " << other_project.slug << "\n"; return 1; }
			for(const TodoItem& other : other_items) {
				if(other_project.slug == project && FindIndex(other.dependencies, seq) >= 0) {
					Cerr() << "Manager: todo " << other.seq << " depends on this item\n";
					return 1;
				}
				if(FindIndex(other.external_dependencies, target_ref) >= 0) {
					Cerr() << "Manager: todo is referenced by another project and cannot be deleted\n";
					return 1;
				}
			}
		}
		String path = TodoPath(store, item);
		if(!FileDelete(path)) { Cerr() << "Manager: cannot delete " << path << "\n"; return 1; }
		return 0;
	}
	else if(action == "dependency") {
		if(args.GetCount() != 5 || (args[3] != "add" && args[3] != "remove")) { Cerr() << "usage: mgr todo dependency <project> <id> {add|remove} <todo-id|org/repo/todo-id>\n"; return 1; }
		String dep_project;
		int dep_id;
		if(!ParseDependencyReference(args[4], project, dep_project, dep_id)) {
			Cerr() << "Manager: dependency must be an ID or <org>/<repo>/<todo-id>\n";
			return 1;
		}
		if(dep_project == project) {
			int existing = FindIndex(item.dependencies, dep_id);
			if(args[3] == "add") {
				if(FindTodo(items, dep_id) < 0) { Cerr() << "Manager: dependency todo not found: " << dep_id << "\n"; return 1; }
				if(dep_id == seq || existing >= 0) { Cerr() << "Manager: duplicate or self dependency\n"; return 1; }
				item.dependencies.Add(dep_id);
				String error;
				if(!ValidateTodoGraph(store, project, items, error)) { item.dependencies.Remove(item.dependencies.GetCount() - 1); Cerr() << "Manager: " << error << "\n"; return 1; }
			}
			else {
				if(existing < 0) { Cerr() << "Manager: dependency not found\n"; return 1; }
				item.dependencies.Remove(existing);
			}
		}
		else {
			String canonical = CanonicalTodoReference(dep_project, dep_id);
			int existing = FindIndex(item.external_dependencies, canonical);
			if(args[3] == "add") {
				String error;
				TodoItem target;
				String resolved_project;
				int resolved_id;
				if(!LoadExternalTodo(store, project, canonical, resolved_project, resolved_id, target, error)) { Cerr() << "Manager: " << error << "\n"; return 1; }
				if(existing >= 0) { Cerr() << "Manager: duplicate dependency " << canonical << "\n"; return 1; }
				item.external_dependencies.Add(canonical);
				if(!ValidateTodoGraph(store, project, items, error)) { item.external_dependencies.Remove(item.external_dependencies.GetCount() - 1); Cerr() << "Manager: " << error << "\n"; return 1; }
			}
			else {
				if(existing < 0) { Cerr() << "Manager: dependency not found: " << canonical << "\n"; return 1; }
				item.external_dependencies.Remove(existing);
			}
		}
	}
	else if(action == "note") {
		if(args.GetCount() < 4) { Cerr() << "usage: mgr todo note <project> <id> {add|list} [text]\n"; return 1; }
		if(args[3] == "list") {
			for(const TodoNote& note : item.notes) Cout() << note.timestamp << "\t" << note.text << "\n";
			return 0;
		}
		if(args[3] != "add" || args.GetCount() != 5 || args[4].IsEmpty()) return 1;
		if(item.state != "active") { Cerr() << "Manager: notes may only be appended to an active todo item\n"; return 1; }
		TodoNote note;
		note.timestamp = GetSysTime();
		note.text = args[4];
		item.notes.Add(pick(note));
	}
	else { Cerr() << "Manager: unknown todo action " << action << "\n"; return 1; }
	if(!ValidateTodoGraph(store, project, items, graph_error)) { Cerr() << "Manager: " << graph_error << "\n"; return 1; }
	if(!SaveTodo(store, item)) { Cerr() << "Manager: failed to save todo " << seq << "\n"; return 1; }
	return 0;
}

END_UPP_NAMESPACE
