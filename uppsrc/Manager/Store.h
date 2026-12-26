#ifndef _Manager_Store_h_
#define _Manager_Store_h_

// Internal: one org -> root-directory binding held by ManagerStore.
struct ManagerOrgRoot : Moveable<ManagerOrgRoot> {
	String org;
	String dir;
};

// Stores projects under <root>/<organization>/<repository>. Orgs with a
// binding are stored under their own root instead of the default one.

class ManagerStore {
public:
	ManagerStore();

	String RootDir() const     { return root_dir; }
	void SetRootDir(const String& dir);
	String ProjectsDir() const { return root_dir; }

	// Org -> root bindings. Wire ApplyConfigBindings() once after SetRootDir.
	void SetOrgRoot(const String& org, const String& dir);
	void ApplyConfigBindings();
	const Vector<ManagerOrgRoot>& OrgRootBindings() const { return org_roots; }

	// Resolves to <resolved-org-root>/<slug>; public so callers (e.g. memory
	// scoping) route through the same org -> root mapping as storage.
	String ProjectDir(const String& slug) const;

	// Loads all projects (each project subtree fully). Returns false if a
	// file is malformed (offending path is reported via Cerr). Also scans the
	// bound roots' subtrees of their bound orgs.
	bool LoadAll();

	// ---------- Projects ----------
	bool SaveProject(const Project& p);
	bool DeleteProject(const String& slug);              // removes whole subtree
	const Project* FindProject(const String& slug) const;
	const Project* FindProjectByTitle(const String& title) const;
	String ResolveProjectSlug(const String& slug_or_title) const;  // "" if not found

	// ---------- Phases (per project) ----------
	String PhasesDir(const String& project_slug) const;
	bool SavePhase(const Phase& p);
	bool DeletePhase(const String& project_slug, int seq);
	const Phase* FindPhase(const String& project_slug, int seq) const;
	const Phase* FindPhaseByTitle(const String& project_slug, const String& title) const;
	int NextPhaseSeq(const String& project_slug) const;

	// ---------- Tasks (per project) ----------
	String TasksDir(const String& project_slug) const;
	bool SaveTask(const Task& t);
	bool DeleteTask(const String& project_slug, int seq);
	const Task* FindTask(const String& project_slug, int seq) const;
	const Task* FindTaskByTitle(const String& project_slug, const String& title) const;
	int NextTaskSeq(const String& project_slug) const;

	// ---------- Packages (per project) ----------
	String PackagesDir(const String& project_slug) const;
	bool SavePackage(const Package& p);
	const Package* FindPackage(const String& project_slug, const String& title) const;
	Vector<const Package*> PackagesFor(const String& project_slug) const;

	// Read-only views
	const Vector<Project>& Projects() const { return projects; }
	Vector<const Phase*> PhasesFor(const String& project_slug) const;
	Vector<const Task*>  TasksFor(const String& project_slug) const;
	Vector<const Task*>  TasksForPhase(const String& project_slug, int phase_seq) const;

	static String FileNameFor(int seq, const String& slug);

private:
	String          root_dir;
	Vector<ManagerOrgRoot> org_roots;   // bound orgs; empty => single-root behavior
	Vector<Project> projects;
	Vector<Phase>   phases;   // all projects' phases; sort by (project, seq)
	Vector<Task>    tasks;    // all projects' tasks;  sort by (project, seq)
	Vector<Package> packages; // all projects' packages; sort by (project, title)

	static String PadSeq(int seq);
	String        ProjectFile(const String& slug) const;
	String        PhasePath(const Phase& p) const;
	String        TaskPath(const Task& t) const;
	bool          LoadProject(const String& slug);
	String        PackagePath(const Package& p) const;
	bool          DeleteByPattern(const String& dir, int seq);
};

#endif
