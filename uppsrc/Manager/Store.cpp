#include "Manager.h"

NAMESPACE_UPP

ManagerStore::ManagerStore() {
	private_root = NormalizePath(AppendFileName(GetHomeDirectory(), "Plans"));
	public_root = NormalizePath(AppendFileName(AppendFileName(GetHomeDirectory(), "OuluBSD"), "Plans"));
}


void ManagerStore::SetRoots(const String& private_dir, const String& public_dir) {
	private_root = NormalizePath(private_dir);
	public_root = NormalizePath(public_dir);
	projects.Clear();
	phases.Clear();
	tasks.Clear();
	project_ids.Clear();
	project_roots.Clear();
}

void ManagerStore::SetRootDir(const String& dir) {
	SetRoots(dir, public_root);
}

String ManagerStore::RootDirForVisibility(const String& visibility) const {
	return visibility == "public" ? public_root : private_root;
}

String ManagerStore::RootDir(const String& project_slug) const {
	int i = project_ids.Find(project_slug);
	if(i >= 0) return project_roots[i];
	const Project* p = FindProject(project_slug);
	return RootDirForVisibility(p ? p->visibility : String("private"));
}

String ManagerStore::ProjectVisibility(const String& project_slug) const {
	const Project* p = FindProject(project_slug);
	return p ? p->visibility : String();
}

String ManagerStore::ProjectDataDir(const String& project_slug) const {
	return AppendFileName(RootDir(project_slug), project_slug);
}

String ManagerStore::PadSeq(int seq) {
	return Format("%03d", seq);
}

String ManagerStore::FileNameFor(int seq, const String& slug) {
	return PadSeq(seq) + "-" + slug + ".json";
}

String ManagerStore::ProjectDir(const String& slug) const {
	return ProjectDataDir(slug);
}

String ManagerStore::ProjectFile(const String& slug) const {
	return AppendFileName(ProjectDir(slug), "project.json");
}

String ManagerStore::PhasesDir(const String& project_slug) const {
	return AppendFileName(ProjectDir(project_slug), "phases");
}

String ManagerStore::TasksDir(const String& project_slug) const {
	return AppendFileName(ProjectDir(project_slug), "tasks");
}

String ManagerStore::PhasePath(const Phase& p) const {
	return AppendFileName(PhasesDir(p.project), FileNameFor(p.seq, p.slug));
}

String ManagerStore::TaskPath(const Task& t) const {
	return AppendFileName(TasksDir(t.project), FileNameFor(t.seq, t.slug));
}

bool ManagerStore::LoadAll() {
	projects.Clear();
	phases.Clear();
	tasks.Clear();
	project_ids.Clear();
	project_roots.Clear();

	auto scan_root = [&](const String& root) -> bool {
		if(!DirectoryExists(root)) return true;
		FindFile org(AppendFileName(root, "*"));
		while(org) {
			if(org.IsDirectory() && org.GetName() != "." && org.GetName() != "..") {
				FindFile repo(AppendFileName(org.GetPath(), "*"));
				while(repo) {
					if(repo.IsDirectory() && repo.GetName() != "." && repo.GetName() != ".." && FileExists(AppendFileName(repo.GetPath(), "project.json"))) {
						String slug = org.GetName() + "/" + repo.GetName();
						if(project_ids.Find(slug) >= 0) {
							Cerr() << "Manager: project exists in both configured roots: " << slug << "\n";
							return false;
						}
						project_ids.Add(slug);
						project_roots.Add(root);
						if(!LoadProject(slug, root)) return false;
					}
					repo.Next();
				}
			}
			org.Next();
		}
		return true;
	};

	if(!scan_root(private_root)) return false;
	if(public_root != private_root && !scan_root(public_root)) return false;

	Sort(phases, [](const Phase& a, const Phase& b) {
		if(a.project != b.project) return a.project < b.project;
		return a.seq < b.seq;
	});
	Sort(tasks, [](const Task& a, const Task& b) {
		if(a.project != b.project) return a.project < b.project;
		return a.seq < b.seq;
	});
	return true;
}

bool ManagerStore::LoadProject(const String& slug, const String& root) {
	String proj_path = ProjectFile(slug);
	Project p;
	p.slug = slug;
	if(FileExists(proj_path)) {
		String content = LoadFile(proj_path);
		if(content.IsEmpty()) {
			Cerr() << "Manager: cannot read " << proj_path << "\n";
			return false;
		}
		if(!LoadFromJson(p, content)) {
			Cerr() << "Manager: malformed JSON in " << proj_path << "\n";
			return false;
		}
		// reassert directory-derived slug (path is source of truth)
		p.slug = slug;
		int slash = slug.Find('/');
		p.org = slash >= 0 ? slug.Left(slash) : String();
		if(p.visibility.IsEmpty())
			p.visibility = root == public_root ? "public" : "private";
		if(p.visibility != "private" && p.visibility != "public") {
			Cerr() << "Manager: invalid visibility in " << proj_path << " (expected private or public)\n";
			return false;
		}
	}
	else {
		Cerr() << "Manager: missing " << proj_path << "\n";
		return false;
	}
	projects.Add(p);

	String phases_dir = PhasesDir(slug);
	if(DirectoryExists(phases_dir)) {
		FindFile ff(AppendFileName(phases_dir, "*.json"));
		while(ff) {
			if(ff.IsFile()) {
				String path = ff.GetPath();
				String content = LoadFile(path);
				if(content.IsEmpty()) {
					Cerr() << "Manager: cannot read " << path << "\n";
					return false;
				}
				Phase ph;
				if(!LoadFromJson(ph, content)) {
					Cerr() << "Manager: malformed JSON in " << path << "\n";
					return false;
				}
				ph.project = slug;  // path is source of truth
				phases.Add(ph);
			}
			ff.Next();
		}
	}

	String tasks_dir = TasksDir(slug);
	if(DirectoryExists(tasks_dir)) {
		FindFile ff(AppendFileName(tasks_dir, "*.json"));
		while(ff) {
			if(ff.IsFile()) {
				String path = ff.GetPath();
				String content = LoadFile(path);
				if(content.IsEmpty()) {
					Cerr() << "Manager: cannot read " << path << "\n";
					return false;
				}
				Task t;
				if(!LoadFromJson(t, content)) {
					Cerr() << "Manager: malformed JSON in " << path << "\n";
					return false;
				}
				t.project = slug;
				tasks.Add(t);
			}
			ff.Next();
		}
	}

	return true;
}

// ---------- Projects ----------

bool ManagerStore::SaveProject(const Project& p) {
	if(p.visibility != "private" && p.visibility != "public") {
		Cerr() << "Manager: project visibility must be private or public\n";
		return false;
	}
	int root_index = project_ids.Find(p.slug);
	if(root_index < 0) {
		project_ids.Add(p.slug);
		project_roots.Add(RootDirForVisibility(p.visibility));
	}
	else if(project_roots[root_index] != RootDirForVisibility(p.visibility)) {
		Cerr() << "Manager: changing project visibility requires moving the project to its configured root first\n";
		return false;
	}
	String dir = ProjectDir(p.slug);
	if(!RealizeDirectory(dir)) {
		Cerr() << "Manager: failed to create " << dir << "\n";
		return false;
	}
	if(!RealizeDirectory(PhasesDir(p.slug))) {
		Cerr() << "Manager: failed to create " << PhasesDir(p.slug) << "\n";
		return false;
	}
	if(!RealizeDirectory(TasksDir(p.slug))) {
		Cerr() << "Manager: failed to create " << TasksDir(p.slug) << "\n";
		return false;
	}
	String path = ProjectFile(p.slug);
	if(!StoreAsJsonFile(p, path, true)) {
		Cerr() << "Manager: failed to write " << path << "\n";
		return false;
	}
	return true;
}

namespace {
bool CopyDirectoryTree(const String& source, const String& target) {
	if(!RealizeDirectory(target)) return false;
	FindFile ff(AppendFileName(source, "*"));
	while(ff) {
		String to = AppendFileName(target, ff.GetName());
		if(ff.IsDirectory()) {
			if(ff.GetName() != "." && ff.GetName() != ".." && !CopyDirectoryTree(ff.GetPath(), to)) return false;
		}
		else if(ff.IsFile() && !FileCopy(ff.GetPath(), to))
			return false;
		ff.Next();
	}
	return true;
}
}

bool ManagerStore::MoveProject(const String& slug, const String& visibility) {
	if(visibility != "private" && visibility != "public") {
		Cerr() << "Manager: visibility must be private or public\n";
		return false;
	}
	const Project* existing = FindProject(slug);
	if(!existing) return false;
	int index = project_ids.Find(slug);
	if(index < 0) return false;
	String from_root = project_roots[index];
	String to_root = RootDirForVisibility(visibility);
	if(from_root == to_root) {
		Project updated = *existing;
		updated.visibility = visibility;
		return SaveProject(updated);
	}
	String from = AppendFileName(from_root, slug);
	String to = AppendFileName(to_root, slug);
	if(DirectoryExists(to)) {
		Cerr() << "Manager: destination project already exists: " << to << "\n";
		return false;
	}
	if(!CopyDirectoryTree(from, to)) {
		DeleteFolderDeep(to);
		Cerr() << "Manager: cannot copy project to " << to << "\n";
		return false;
	}
	project_roots[index] = to_root;
	Project updated = *existing;
	updated.visibility = visibility;
	if(!SaveProject(updated)) {
		project_roots[index] = from_root;
		DeleteFolderDeep(to);
		return false;
	}
	if(!DeleteFolderDeep(from)) {
		Cerr() << "Manager: copied project but cannot remove old location: " << from << "\n";
		return false;
	}
	for(Project& p : projects)
		if(p.slug == slug) { p.visibility = visibility; break; }
	return true;
}

bool ManagerStore::DeleteProject(const String& slug) {
	String dir = ProjectDir(slug);
	if(!DirectoryExists(dir))
		return false;
	return DeleteFolderDeep(dir);
}

const Project* ManagerStore::FindProject(const String& slug) const {
	for(const auto& p : projects)
		if(p.slug == slug) return &p;
	return nullptr;
}

const Project* ManagerStore::FindProjectByTitle(const String& title) const {
	for(const auto& p : projects)
		if(p.title == title) return &p;
	return nullptr;
}

String ManagerStore::ResolveProjectSlug(const String& slug_or_title) const {
	if(FindProject(slug_or_title))
		return slug_or_title;
	// try slugified version, then title lookup
	String slugified = ManagerSlugify(slug_or_title);
	if(FindProject(slugified))
		return slugified;
	const Project* p = FindProjectByTitle(slug_or_title);
	if(p) return p->slug;
	return String();
}

// ---------- Phases ----------

bool ManagerStore::DeleteByPattern(const String& dir, int seq) {
	if(!DirectoryExists(dir)) return false;
	bool found = false;
	FindFile ff(AppendFileName(dir, PadSeq(seq) + "-*.json"));
	while(ff) {
		if(ff.IsFile()) {
			FileDelete(ff.GetPath());
			found = true;
		}
		ff.Next();
	}
	return found;
}

bool ManagerStore::SavePhase(const Phase& p) {
	String dir = PhasesDir(p.project);
	if(!RealizeDirectory(dir)) {
		Cerr() << "Manager: failed to create " << dir << "\n";
		return false;
	}

	String new_path = PhasePath(p);
	FindFile ff(AppendFileName(dir, PadSeq(p.seq) + "-*.json"));
	while(ff) {
		if(ff.IsFile()) {
			String existing = ff.GetPath();
			if(existing != new_path)
				FileDelete(existing);
		}
		ff.Next();
	}

	if(!StoreAsJsonFile(p, new_path, true)) {
		Cerr() << "Manager: failed to write " << new_path << "\n";
		return false;
	}
	return true;
}

bool ManagerStore::DeletePhase(const String& project_slug, int seq) {
	return DeleteByPattern(PhasesDir(project_slug), seq);
}

const Phase* ManagerStore::FindPhase(const String& project_slug, int seq) const {
	for(const auto& p : phases)
		if(p.project == project_slug && p.seq == seq) return &p;
	return nullptr;
}

const Phase* ManagerStore::FindPhaseByTitle(const String& project_slug, const String& title) const {
	for(const auto& p : phases)
		if(p.project == project_slug && p.title == title) return &p;
	return nullptr;
}

int ManagerStore::NextPhaseSeq(const String& project_slug) const {
	int max_seq = 0;
	for(const auto& p : phases)
		if(p.project == project_slug && p.seq > max_seq) max_seq = p.seq;
	return max_seq + 1;
}

// ---------- Tasks ----------

bool ManagerStore::SaveTask(const Task& t) {
	String dir = TasksDir(t.project);
	if(!RealizeDirectory(dir)) {
		Cerr() << "Manager: failed to create " << dir << "\n";
		return false;
	}

	String new_path = TaskPath(t);
	FindFile ff(AppendFileName(dir, PadSeq(t.seq) + "-*.json"));
	while(ff) {
		if(ff.IsFile()) {
			String existing = ff.GetPath();
			if(existing != new_path)
				FileDelete(existing);
		}
		ff.Next();
	}

	if(!StoreAsJsonFile(t, new_path, true)) {
		Cerr() << "Manager: failed to write " << new_path << "\n";
		return false;
	}
	return true;
}

bool ManagerStore::DeleteTask(const String& project_slug, int seq) {
	return DeleteByPattern(TasksDir(project_slug), seq);
}

const Task* ManagerStore::FindTask(const String& project_slug, int seq) const {
	for(const auto& t : tasks)
		if(t.project == project_slug && t.seq == seq) return &t;
	return nullptr;
}

const Task* ManagerStore::FindTaskByTitle(const String& project_slug, const String& title) const {
	for(const auto& t : tasks)
		if(t.project == project_slug && t.title == title) return &t;
	return nullptr;
}

int ManagerStore::NextTaskSeq(const String& project_slug) const {
	int max_seq = 0;
	for(const auto& t : tasks)
		if(t.project == project_slug && t.seq > max_seq) max_seq = t.seq;
	return max_seq + 1;
}

// ---------- Views ----------

Vector<const Phase*> ManagerStore::PhasesFor(const String& project_slug) const {
	Vector<const Phase*> out;
	for(const auto& p : phases)
		if(p.project == project_slug) out.Add(&p);
	return out;
}

Vector<const Task*> ManagerStore::TasksFor(const String& project_slug) const {
	Vector<const Task*> out;
	for(const auto& t : tasks)
		if(t.project == project_slug) out.Add(&t);
	return out;
}

Vector<const Task*> ManagerStore::TasksForPhase(const String& project_slug, int phase_seq) const {
	Vector<const Task*> out;
	for(const auto& t : tasks)
		if(t.project == project_slug && t.phase_seq == phase_seq) out.Add(&t);
	return out;
}

END_UPP_NAMESPACE
