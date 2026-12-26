#include "Manager.h"

NAMESPACE_UPP

ManagerStore::ManagerStore() {
	root_dir = NormalizePath(AppendFileName(GetCurrentDirectory(), "mgr"));
}

void ManagerStore::SetRootDir(const String& dir) {
	if(root_dir == dir)
		return;
	root_dir = dir;
	projects.Clear();
	phases.Clear();
	tasks.Clear();
	packages.Clear();
}

String ManagerStore::PadSeq(int seq) {
	return Format("%03d", seq);
}

String ManagerStore::FileNameFor(int seq, const String& slug) {
	return PadSeq(seq) + "-" + slug + ".json";
}

void ManagerStore::SetOrgRoot(const String& org, const String& dir) {
	for(int i = 0; i < org_roots.GetCount(); i++) {
		if(org_roots[i].org == org) {
			org_roots[i].dir = dir;
			return;
		}
	}
	ManagerOrgRoot r;
	r.org = org;
	r.dir = dir;
	org_roots.Add(pick(r));
}

void ManagerStore::ApplyConfigBindings() {
	org_roots.Clear();
	Vector<ManagerRootBinding> bindings;
	if(!ManagerLoadRootBindings(bindings))
		return;   // malformed config already reported via Cerr by the reader
	for(int i = 0; i < bindings.GetCount(); i++)
		SetOrgRoot(bindings[i].org, bindings[i].dir);
}

String ManagerStore::ProjectDir(const String& slug) const {
	int slash = slug.Find('/');
	String org = slash >= 0 ? slug.Left(slash) : String();
	String base = ProjectsDir();
	if(!org.IsEmpty()) {
		for(int i = 0; i < org_roots.GetCount(); i++) {
			if(org_roots[i].org == org) {
				base = org_roots[i].dir;
				break;
			}
		}
	}
	return AppendFileName(base, slug);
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
	packages.Clear();

	if(DirectoryExists(ProjectsDir())) {
		FindFile org(AppendFileName(ProjectsDir(), "*"));
		while(org) {
			if(org.IsDirectory() && org.GetName() != "." && org.GetName() != "..") {
				FindFile repo(AppendFileName(org.GetPath(), "*"));
				while(repo) {
					if(repo.IsDirectory() && repo.GetName() != "." && repo.GetName() != ".." && FileExists(AppendFileName(repo.GetPath(), "project.json")))
						if(!LoadProject(org.GetName() + "/" + repo.GetName())) return false;
					repo.Next();
				}
			}
			org.Next();
		}
	}

	// Bound orgs live under their own roots; scan those subtrees too so
	// projects stored there are rediscovered. FindProject guards against
	// double loads when a bound root sits inside the default one.
	for(int i = 0; i < org_roots.GetCount(); i++) {
		String org_dir = AppendFileName(org_roots[i].dir, org_roots[i].org);
		if(!DirectoryExists(org_dir))
			continue;
		FindFile repo(AppendFileName(org_dir, "*"));
		while(repo) {
			if(repo.IsDirectory() && repo.GetName() != "." && repo.GetName() != ".." && FileExists(AppendFileName(repo.GetPath(), "project.json"))) {
				String slug = org_roots[i].org + "/" + repo.GetName();
				if(!FindProject(slug) && !LoadProject(slug))
					return false;
			}
			repo.Next();
		}
	}

	Sort(phases, [](const Phase& a, const Phase& b) {
		if(a.project != b.project) return a.project < b.project;
		return a.seq < b.seq;
	});
	Sort(tasks, [](const Task& a, const Task& b) {
		if(a.project != b.project) return a.project < b.project;
		return a.seq < b.seq;
	});
	Sort(packages, [](const Package& a, const Package& b) {
		if(a.project != b.project) return a.project < b.project;
		return a.title < b.title;
	});
	return true;
}

bool ManagerStore::LoadProject(const String& slug) {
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
				if(!IsValidTaskParticipation(t.participation)) {
					Cerr() << "Manager: invalid task participation in " << path << "\n";
					return false;
				}
				t.project = slug;
				tasks.Add(t);
			}
			ff.Next();
		}
	}

	String packages_dir = PackagesDir(slug);
	if(DirectoryExists(packages_dir)) {
		FindFile ff(AppendFileName(packages_dir, "*.json"));
		while(ff) {
			if(ff.IsFile()) {
				String path = ff.GetPath();
				String content = LoadFile(path);
				if(content.IsEmpty()) {
					Cerr() << "Manager: cannot read " << path << "\n";
					return false;
				}
				Package pk;
				if(!LoadFromJson(pk, content)) {
					Cerr() << "Manager: malformed JSON in " << path << "\n";
					return false;
				}
				pk.project = slug;  // path is source of truth
				packages.Add(pk);
			}
			ff.Next();
		}
	}

	return true;
}

// ---------- Projects ----------

bool ManagerStore::SaveProject(const Project& p) {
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
	if(!IsValidTaskParticipation(t.participation)) {
		Cerr() << "Manager: participation must be agent-doable, human-operator-required, or human-only\n";
		return false;
	}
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


// ---------- Packages ----------

String ManagerStore::PackagesDir(const String& project_slug) const {
	return AppendFileName(ProjectDir(project_slug), "packages");
}

String ManagerStore::PackagePath(const Package& p) const {
	return AppendFileName(PackagesDir(p.project), p.title + ".json");
}

bool ManagerStore::SavePackage(const Package& p) {
	if(!RealizeDirectory(PackagesDir(p.project))) {
		Cerr() << "Manager: failed to create " << PackagesDir(p.project) << "\n";
		return false;
	}
	String path = PackagePath(p);
	if(!StoreAsJsonFile(p, path, true)) {
		Cerr() << "Manager: failed to write " << path << "\n";
		return false;
	}
	// keep the in-memory view in step with the file
	for(Package& q : packages)
		if(q.project == p.project && q.title == p.title) {
			q = p;
			return true;
		}
	packages.Add(p);
	return true;
}

const Package* ManagerStore::FindPackage(const String& project_slug, const String& title) const {
	for(const Package& p : packages)
		if(p.project == project_slug && p.title == title) return &p;
	return nullptr;
}

Vector<const Package*> ManagerStore::PackagesFor(const String& project_slug) const {
	Vector<const Package*> r;
	for(const Package& p : packages)
		if(p.project == project_slug) r.Add(&p);
	return r;
}

END_UPP_NAMESPACE
