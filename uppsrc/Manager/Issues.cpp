#include "Manager.h"

NAMESPACE_UPP

namespace {
struct IssueRecord : Moveable<IssueRecord> {
	IssueRecord() {}
	IssueRecord(const IssueRecord& o) { *this = o; }
	void operator=(const IssueRecord& o) {
		seq = o.seq;
		title = o.title;
		description = o.description;
		status = o.status;
		slug = o.slug;
		references = o.references;
		tasks <<= o.tasks;
		commits <<= o.commits;
	}
	int    seq = 0;             // 1-based, per-project sequence
	String title;
	String description;
	String status;              // open, in-progress, resolved, closed (free-form)
	String slug;
	String references;          // free-form: links, notes, memory names
	Vector<int> tasks;          // linked task sequence numbers
	Vector<String> commits;     // linked commit SHAs

	void Jsonize(JsonIO& jio) {
		jio("seq", seq)("title", title)("description", description)("status", status)
		   ("slug", slug)("references", references)("tasks", tasks)("commits", commits);
	}
};

String IssuesDirOf(ManagerStore& store, const String& project) {
	return AppendFileName(AppendFileName(store.RootDir(), project), "issues");
}

Vector<IssueRecord> LoadIssues(const String& dir, bool& ok) {
	Vector<IssueRecord> issues;
	ok = true;
	if(!DirectoryExists(dir))
		return issues;
	FindFile ff(AppendFileName(dir, "*.json"));
	while(ff) {
		if(ff.IsFile()) {
			IssueRecord r;
			if(!LoadFromJson(r, LoadFile(ff.GetPath()))) {
				Cerr() << "Manager: invalid issue: " << ff.GetPath() << "\n";
				ok = false;
				return issues;
			}
			issues.Add(r);
		}
		ff.Next();
	}
	Sort(issues, [](const IssueRecord& a, const IssueRecord& b) { return a.seq < b.seq; });
	return issues;
}

int NextIssueSeq(const Vector<IssueRecord>& issues) {
	int max_seq = 0;
	for(const IssueRecord& r : issues)
		if(r.seq > max_seq) max_seq = r.seq;
	return max_seq + 1;
}

bool SaveIssue(const String& dir, const IssueRecord& r) {
	if(!RealizeDirectory(dir)) {
		Cerr() << "Manager: failed to create " << dir << "\n";
		return false;
	}
	String keep = AppendFileName(dir, ManagerStore::FileNameFor(r.seq, r.slug));
	FindFile ff(AppendFileName(dir, Format("%03d", r.seq) + "-*.json"));
	while(ff) {
		if(ff.IsFile() && ff.GetPath() != keep)
			FileDelete(ff.GetPath());
		ff.Next();
	}
	if(!StoreAsJsonFile(r, keep, true)) {
		Cerr() << "Manager: failed to write " << keep << "\n";
		return false;
	}
	return true;
}

const IssueRecord* FindIssue(const Vector<IssueRecord>& issues, int seq) {
	for(const IssueRecord& r : issues)
		if(r.seq == seq) return &r;
	return nullptr;
}

bool ValidCommitSha(const String& sha) {
	if(sha.GetCount() < 4 || sha.GetCount() > 40) return false;
	for(int i = 0; i < sha.GetCount(); i++) {
		int c = sha[i];
		if(!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
			return false;
	}
	return true;
}

void PrintIssue(const IssueRecord& r) {
	Cout() << "issue " << r.seq << " \"" << r.title << "\"\n";
	Cout() << "    status: " << (r.status.IsEmpty() ? String("open") : r.status) << "\n";
	if(!r.description.IsEmpty()) Cout() << "    description: " << r.description << "\n";
	if(r.tasks.GetCount()) {
		Cout() << "    tasks:";
		for(int seq : r.tasks) Cout() << " " << seq;
		Cout() << "\n";
	}
	if(r.commits.GetCount()) {
		Cout() << "    commits:";
		for(const String& sha : r.commits) Cout() << " " << sha;
		Cout() << "\n";
	}
	if(!r.references.IsEmpty()) Cout() << "    references: " << r.references << "\n";
}
} // namespace

int CmdIssue(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 2) {
		Cerr() << "usage:\n"
		       << "  Manager issue add    <org/repo> <title> [description]\n"
		       << "  Manager issue list   <org/repo> [<status>]\n"
		       << "  Manager issue show   <org/repo> <id>\n"
		       << "  Manager issue set    <org/repo> <id> {title|description|status|references} <value>\n"
		       << "  Manager issue link   <org/repo> <id> task <task-seq>\n"
		       << "  Manager issue link   <org/repo> <id> commit <sha>\n"
		       << "  Manager issue unlink <org/repo> <id> task <task-seq>\n"
		       << "  Manager issue unlink <org/repo> <id> commit <sha>\n"
		       << "  Manager issue delete <org/repo> <id>\n";
		return 1;
	}
	String action = args[0];
	String project = store.ResolveProjectSlug(args[1]);
	if(project.IsEmpty()) {
		Cerr() << "Manager: project not found: " << args[1] << "\n";
		return 1;
	}
	String dir = IssuesDirOf(store, project);

	if(action == "add") {
		if(args.GetCount() != 3 && args.GetCount() != 4) {
			Cerr() << "Manager: usage: issue add <org/repo> <title> [description]\n";
			return 1;
		}
		bool ok = true;
		Vector<IssueRecord> issues = LoadIssues(dir, ok);
		if(!ok) return 1;
		IssueRecord r;
		r.seq = NextIssueSeq(issues);
		r.title = args[2];
		r.slug = ManagerSlugify(r.title);
		r.status = "open";
		if(args.GetCount() == 4) r.description = args[3];
		if(!SaveIssue(dir, r)) return 1;
		Cout() << "added issue " << r.seq << " \"" << r.title << "\" to project " << project << "\n";
		return 0;
	}

	if(action == "list") {
		if(args.GetCount() > 3) {
			Cerr() << "Manager: usage: issue list <org/repo> [<status>]\n";
			return 1;
		}
		bool ok = true;
		Vector<IssueRecord> issues = LoadIssues(dir, ok);
		if(!ok) return 1;
		String filter = args.GetCount() == 3 ? args[2] : String();
		for(const IssueRecord& r : issues) {
			String status = r.status.IsEmpty() ? String("open") : r.status;
			if(!filter.IsEmpty() && status != filter) continue;
			Cout() << "[" << r.seq << "] (" << status << ") " << r.title << "\n";
		}
		return 0;
	}

	bool need_id = action == "show" || action == "set" || action == "link" ||
	               action == "unlink" || action == "delete";
	if(!need_id) {
		Cerr() << "Manager: unknown issue action '" << action << "'\n";
		return 1;
	}
	int id_pos = 2;
	if(args.GetCount() < id_pos + 1) {
		Cerr() << "Manager: issue " << action << " requires an id\n";
		return 1;
	}
	int seq = ScanInt(args[id_pos]);
	if(seq <= 0) {
		Cerr() << "Manager: invalid issue id '" << args[id_pos] << "'\n";
		return 1;
	}
	bool ok = true;
	Vector<IssueRecord> issues = LoadIssues(dir, ok);
	if(!ok) return 1;
	const IssueRecord* found = FindIssue(issues, seq);
	if(!found) {
		Cerr() << "Manager: issue " << seq << " not found in project " << project << "\n";
		return 1;
	}
	IssueRecord r = *found;

	if(action == "show") {
		PrintIssue(r);
		return 0;
	}
	if(action == "delete") {
		String path = AppendFileName(dir, ManagerStore::FileNameFor(r.seq, r.slug));
		if(!FileDelete(path)) {
			Cerr() << "Manager: cannot delete " << path << "\n";
			return 1;
		}
		Cout() << "deleted issue " << seq << "\n";
		return 0;
	}

	if(action == "set") {
		if(args.GetCount() != 5) {
			Cerr() << "Manager: usage: issue set <org/repo> <id> {title|description|status|references} <value>\n";
			return 1;
		}
		String field = args[3];
		String value = args[4];
		if(field == "title")          { r.title = value; r.slug = ManagerSlugify(value); }
		else if(field == "description") r.description = value;
		else if(field == "status")      r.status = value;
		else if(field == "references")  r.references = value;
		else {
			Cerr() << "Manager: unknown issue field '" << field << "'\n";
			return 1;
		}
		if(!SaveIssue(dir, r)) return 1;
		Cout() << "issue " << seq << ": " << field << " = " << value << "\n";
		return 0;
	}

	// link / unlink
	if(args.GetCount() != 5) {
		Cerr() << "Manager: usage: issue " << action << " <org/repo> <id> {task|commit} <value>\n";
		return 1;
	}
	String kind = args[3];
	String value = args[4];
	if(kind == "task") {
		int task_seq = ScanInt(value);
		if(task_seq <= 0) {
			Cerr() << "Manager: invalid task seq '" << value << "'\n";
			return 1;
		}
		int at = FindIndex(r.tasks, task_seq);
		if(action == "link") {
			if(!store.FindTask(project, task_seq)) {
				Cerr() << "Manager: task " << task_seq << " not found in project " << project << "\n";
				return 1;
			}
			if(at >= 0) {
				Cerr() << "Manager: task " << task_seq << " is already linked to issue " << seq << "\n";
				return 1;
			}
			r.tasks.Add(task_seq);
			Sort(r.tasks);
		}
		else {
			if(at < 0) {
				Cerr() << "Manager: task " << task_seq << " is not linked to issue " << seq << "\n";
				return 1;
			}
			r.tasks.Remove(at);
		}
	}
	else if(kind == "commit") {
		if(!ValidCommitSha(value)) {
			Cerr() << "Manager: invalid commit sha '" << value << "'\n";
			return 1;
		}
		int at = FindIndex(r.commits, value);
		if(action == "link") {
			if(at >= 0) {
				Cerr() << "Manager: commit " << value << " is already linked to issue " << seq << "\n";
				return 1;
			}
			r.commits.Add(value);
			Sort(r.commits);
		}
		else {
			if(at < 0) {
				Cerr() << "Manager: commit " << value << " is not linked to issue " << seq << "\n";
				return 1;
			}
			r.commits.Remove(at);
		}
	}
	else {
		Cerr() << "Manager: issue links are task or commit, not '" << kind << "'\n";
		return 1;
	}
	if(!SaveIssue(dir, r)) return 1;
	Cout() << "issue " << seq << ": " << action << " " << kind << " " << value << "\n";
	return 0;
}

END_UPP_NAMESPACE
