#include "Manager.h"

NAMESPACE_UPP

static bool IsSkippedDir(const String& name) {
	return name == "staged" || name == "patches" || name == "bin" || name == "out"
	    || name == "build" || name == ".git" || name == "upptst" || name == "autotest"
	    || name.StartsWith(".");
}

// Top-level directories whose packages are not scanned, per project. ai-upp keeps
// its tutorial, example and reference copies of packages next to the real ones.
// Only the top level is excluded, so a same-named directory elsewhere still scans.
static bool IsSkippedTopDir(const String& slug, const String& rel, const String& name) {
	if(!rel.IsEmpty() || slug != "OuluBSD/ai-upp")
		return false;
	return name == "tutorial" || name == "examples" || name == "reference";
}

static int SlashDepth(const String& rel) {
	int n = 0;
	for(int c : rel)
		if(c == '/') n++;
	return n;
}

static bool AllDigits(const String& s) {
	if(s.IsEmpty()) return false;
	for(int c : s)
		if(c < '0' || c > '9') return false;
	return true;
}

static String PadTo(const String& s, int w) {
	String r = s;
	while(r.GetCount() < w) r << ' ';
	return r;
}

static String Scalar(int v) {
	return AsString(v);
}

String ManagerRepoDir(const String& project_slug) {
	int slash = project_slug.Find('/');
	if(slash < 0) return String();
	String org = project_slug.Left(slash);
	String repo = project_slug.Mid(slash + 1);
	Vector<ManagerScanRoot> roots;
	if(!ManagerLoadScanRoots(roots))
		return String();
	for(const ManagerScanRoot& r : roots)
		if(r.org == org)
			return AppendFileName(r.dir, repo);
	return String();   // no scan root for this org: caller must refuse
}

int ManagerPackageScore(const Package& p) {
	int u = ManagerEffectiveScale(p.urgency);
	int s = ManagerEffectiveScale(p.strategy);
	return u + s;
}

bool ManagerReadUpp(const String& upp_path, String& description, String& color) {
	String s = LoadFile(upp_path);
	if(s.IsEmpty()) return false;
	Vector<String> lines = Split(s, '\n', false);
	for(const String& ln : lines) {
		String t = TrimLeft(ln);
		if(!t.StartsWith("description"))
			continue;
		int q1 = t.Find('"');
		int q2 = t.ReverseFind('"');
		if(q1 < 0 || q2 <= q1)
			return false;
		String body = t.Mid(q1 + 1, q2 - q1 - 1);
		int k = body.Find("\\377");
		if(k >= 0) {
			description = body.Left(k);
			color = body.Mid(k + 4);
		}
		else {
			description = body;
			color.Clear();
		}
		return true;
	}
	return false;
}

bool ManagerWriteUpp(const String& upp_path, const String& description, const String& color, String& err) {
	if(description.Find('"') >= 0 || description.Find('\\') >= 0 || description.Find('\n') >= 0) {
		err = "description may not contain quotes, backslashes or newlines";
		return false;
	}
	String s = LoadFile(upp_path);
	if(s.IsEmpty()) {
		err = "cannot read " + upp_path;
		return false;
	}
	String body = description;
	if(!color.IsEmpty())
		body << "\\377" << color;
	Vector<String> lines = Split(s, '\n', false);
	bool done = false;
	for(String& ln : lines) {
		String t = TrimLeft(ln);
		if(!t.StartsWith("description"))
			continue;
		String indent = ln.Left(ln.GetCount() - t.GetCount());
		ln = indent + "description \"" + body + "\";";
		done = true;
		break;
	}
	if(!done) {
		err = "no description line in " + upp_path;
		return false;
	}
	String out = Join(lines, "\n");
	if(out == s)
		return true;
	if(!SaveFile(upp_path, out)) {
		err = "cannot write " + upp_path;
		return false;
	}
	return true;
}

// ---------- listing and lookup ----------

static Vector<const Package*> SortedPackages(const ManagerStore& store, const String& slug) {
	Vector<const Package*> v = store.PackagesFor(slug);
	Sort(v, [](const Package* a, const Package* b) {
		int sa = ManagerPackageScore(*a), sb = ManagerPackageScore(*b);
		if(sa != sb) return sa < sb;
		return a->title < b->title;
	});
	return v;
}

static const Package* ResolvePackage(const ManagerStore& store, const String& slug, const String& key) {
	if(AllDigits(key)) {
		Vector<const Package*> v = SortedPackages(store, slug);
		int n = ScanInt(key);
		if(n >= 1 && n <= v.GetCount()) return v[n - 1];
		return nullptr;
	}
	return store.FindPackage(slug, key);
}

static bool ParseScale(const String& v, int& out) {
	if(!AllDigits(v)) return false;
	int n = ScanInt(v);
	if(n < 0 || n > 5) return false;
	out = n;
	return true;
}

// ---------- CLI ----------

int CmdListPackages(ManagerStore& store, const Vector<String>& args) {
	if(args.IsEmpty()) {
		Cerr() << "usage: Manager list package <project>\n";
		return 1;
	}
	String slug = store.ResolveProjectSlug(args[0]);
	if(slug.IsEmpty()) {
		Cerr() << "Manager: project '" << args[0] << "' not found\n";
		return 1;
	}
	Vector<const Package*> v = SortedPackages(store, slug);
	if(v.IsEmpty()) {
		Cout() << "(no packages in " << slug << "; run 'scan packages')\n";
		return 0;
	}
	for(int i = 0; i < v.GetCount(); i++) {
		const Package& p = *v[i];
		Cout() << PadTo(Scalar(i + 1), 4) << PadTo(p.title, 28)
		       << " s" << ManagerPackageScore(p) << "  urgency " << ManagerScaleText(true, p.urgency)
		       << "  strategy " << ManagerScaleText(false, p.strategy) << "  " << p.description << "\n";
	}
	return 0;
}

int CmdPrintPackage(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 2) {
		Cerr() << "usage: Manager print package <project> <idx|title>\n";
		return 1;
	}
	String slug = store.ResolveProjectSlug(args[0]);
	if(slug.IsEmpty()) {
		Cerr() << "Manager: project '" << args[0] << "' not found\n";
		return 1;
	}
	const Package* p = ResolvePackage(store, slug, args[1]);
	if(!p) {
		Cerr() << "Manager: package '" << args[1] << "' not found in " << slug << "\n";
		return 1;
	}
	Cout() << "package: " << p->title << "\n"
	       << "  project:      " << p->project << "\n"
	       << "  path:         " << p->path << "\n"
	       << "  description:  " << p->description << "\n"
	       << "  color:        " << (p->color.IsEmpty() ? "(none)" : p->color) << "\n"
	       << "  status:       " << p->status << "\n"
	       << "  urgency:      " << ManagerScaleText(true, p->urgency)
	       << (p->urgency_note.IsEmpty() ? String() : "  -- " + p->urgency_note) << "\n"
	       << "  strategy:     " << ManagerScaleText(false, p->strategy)
	       << (p->strategy_note.IsEmpty() ? String() : "  -- " + p->strategy_note) << "\n"
	       << "  score:        " << ManagerPackageScore(*p) << "\n";
	return 0;
}

int CmdSetPackage(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 4) {
		Cerr() << "usage: Manager set package <project> <idx|title> <field> <value> [note]\n"
		       << "fields: description, color, status, urgency, strategy\n";
		return 1;
	}
	String slug = store.ResolveProjectSlug(args[0]);
	if(slug.IsEmpty()) {
		Cerr() << "Manager: project '" << args[0] << "' not found\n";
		return 1;
	}
	const Package* existing = ResolvePackage(store, slug, args[1]);
	if(!existing) {
		Cerr() << "Manager: package '" << args[1] << "' not found in " << slug << "\n";
		return 1;
	}
	Package p = *existing;
	String field = args[2];
	String value = args[3];
	String note = args.GetCount() >= 5 ? args[4] : String();

	if(field == "description") {
		if(value.Find('"') >= 0 || value.Find('\\') >= 0 || value.Find('\n') >= 0) {
			Cerr() << "Manager: description may not contain quotes, backslashes or newlines\n";
			return 1;
		}
		p.description = value;
	}
	else if(field == "color") {
		if(!value.IsEmpty()) {
			Vector<String> rgb = Split(value, ',', false);
			if(rgb.GetCount() != 3 || !AllDigits(rgb[0]) || !AllDigits(rgb[1]) || !AllDigits(rgb[2])
			   || ScanInt(rgb[0]) > 255 || ScanInt(rgb[1]) > 255 || ScanInt(rgb[2]) > 255) {
				Cerr() << "Manager: color must be R,G,B with values 0-255 (empty clears)\n";
				return 1;
			}
		}
		p.color = value;
	}
	else if(field == "status") {
		p.status = value;
	}
	else if(field == "urgency") {
		int n = 0;
		if(value.IsEmpty() || value == "0") n = 0;
		else if(!ParseScale(value, n)) { Cerr() << "Manager: urgency must be 1-5 (0 clears)\n"; return 1; }
		p.urgency = n;
		p.urgency_note = note;
	}
	else if(field == "strategy") {
		int n = 0;
		if(value.IsEmpty() || value == "0") n = 0;
		else if(!ParseScale(value, n)) { Cerr() << "Manager: strategy must be 1-5 (0 clears)\n"; return 1; }
		p.strategy = n;
		p.strategy_note = note;
	}
	else {
		Cerr() << "Manager: unknown package field '" << field << "'\n";
		return 1;
	}
	if(!store.SavePackage(p))
		return 1;
	Cout() << "package " << p.title << ": " << field << " = " << value << "\n";
	return 0;
}

// Scans one repository directory for <title>/<title>.upp packages of one project.
// Adds only packages that are not yet known; never overwrites existing values.
static void ScanRepo(ManagerStore& store, const String& slug, const String& repo_dir, bool dry,
                     Index<String>& seen, int& added, int& existing)
{
	Vector<String> stack;
	stack.Add(String());   // relative paths; "" = repo root
	while(!stack.IsEmpty()) {
		String rel = stack.Pop();
		String dir = rel.IsEmpty() ? repo_dir : AppendFileName(repo_dir, rel);
		if(!rel.IsEmpty()) {
			String title = GetFileName(dir);
			String upp = AppendFileName(dir, title + ".upp");
			if(!title.IsEmpty() && FileExists(upp)) {
				String key = slug + "/" + title;
				if(store.FindPackage(slug, title) || seen.Find(key) >= 0) {
					existing++;
				}
				else {
					Package pk;
					pk.title = title;
					pk.project = slug;
					pk.path = rel;
					String desc, color;
					ManagerReadUpp(upp, desc, color);
					pk.description = desc;
					pk.color = color;
					seen.Add(key);
					if(dry)
						Cout() << "would add " << slug << " " << rel << "\n";
					else if(store.SavePackage(pk))
						Cout() << "added " << slug << " " << rel << "\n";
					else {
						Cerr() << "Manager: failed to save package " << slug << "/" << title << "\n";
						return;
					}
					added++;
				}
			}
		}
		if(rel.IsEmpty() || SlashDepth(rel) < 8) {
			FindFile sub(AppendFileName(dir, "*"));
			while(sub) {
				if(sub.IsDirectory() && !IsSkippedDir(sub.GetName())
				   && !IsSkippedTopDir(slug, rel, sub.GetName())) {
					String child = rel.IsEmpty() ? sub.GetName() : rel + "/" + sub.GetName();
					stack.Add(child);
				}
				sub.Next();
			}
		}
	}
}

int CmdScanPackages(ManagerStore& store, const Vector<String>& args) {
	bool dry = false;
	String root_dir, project;
	for(int i = 0; i < args.GetCount(); i++) {
		const String& a = args[i];
		if(a == "--dry-run") dry = true;
		else if(a == "--root" && i + 1 < args.GetCount()) root_dir = args[++i];
		else if(a == "--project" && i + 1 < args.GetCount()) project = args[++i];
		else if(a != "packages" && a != "package") {
			Cerr() << "usage: Manager scan packages [--dry-run] [--root <repo-dir> --project <slug>]\n";
			return 1;
		}
	}

	int added = 0, existing = 0, skipped = 0;
	Index<String> seen;   // project/title pairs seen in this run, so a dry run matches a real one

	if(!root_dir.IsEmpty() || !project.IsEmpty()) {
		// explicit repo root: scan only one project per invocation; dry-run is optional.
		if(root_dir.IsEmpty() || project.IsEmpty()) {
			Cerr() << "Manager: an explicit root needs --root <repo-dir> and --project <slug>\n";
			return 1;
		}
		String slug = store.ResolveProjectSlug(project);
		if(slug.IsEmpty()) {
			Cerr() << "Manager: project '" << project << "' not found\n";
			return 1;
		}
		if(!DirectoryExists(root_dir)) {
			Cerr() << "Manager: repo root '" << root_dir << "' is not a directory\n";
			return 1;
		}
		ScanRepo(store, slug, NormalizePath(root_dir), dry, seen, added, existing);
	}
	else {
		Vector<ManagerScanRoot> roots;
		if(!ManagerLoadScanRoots(roots))
			return 1;
		if(roots.IsEmpty()) {
			Cerr() << "Manager: no scan roots; add one with: Manager config scan add <dir> <org>\n";
			return 1;
		}
		for(const ManagerScanRoot& root : roots) {
			if(!DirectoryExists(root.dir))
				continue;
			FindFile repos(AppendFileName(root.dir, "*"));
			while(repos) {
				if(repos.IsDirectory() && !IsSkippedDir(repos.GetName())) {
					String slug = root.org + "/" + repos.GetName();
					if(store.FindProject(slug))
						ScanRepo(store, slug, AppendFileName(root.dir, repos.GetName()), dry, seen, added, existing);
					else
						skipped++;
				}
				repos.Next();
			}
		}
	}

	Cout() << (dry ? "dry run: " : "") << added << (dry ? " would be added" : " added")
	       << ", " << existing << " already known, " << skipped
	       << " repositories not in Manager (skipped)\n";
	return 0;
}

int CmdSyncPackage(ManagerStore& store, const Vector<String>& args) {
	// args: <project> [<title>] ; "package"/"packages" is accepted as a leading word
	Vector<String> a;
	for(const String& s : args)
		if(s != "package" && s != "packages") a.Add(s);
	if(a.IsEmpty()) {
		Cerr() << "usage: Manager sync package <project> [<title>]\n";
		return 1;
	}
	String slug = store.ResolveProjectSlug(a[0]);
	if(slug.IsEmpty()) {
		Cerr() << "Manager: project '" << a[0] << "' not found\n";
		return 1;
	}
	Vector<const Package*> targets;
	if(a.GetCount() >= 2) {
		const Package* p = ResolvePackage(store, slug, a[1]);
		if(!p) {
			Cerr() << "Manager: package '" << a[1] << "' not found in " << slug << "\n";
			return 1;
		}
		targets.Add(p);
	}
	else
		targets = store.PackagesFor(slug);

	String repo = ManagerRepoDir(slug);
	if(repo.IsEmpty()) {
		Cerr() << "Manager: no scan root for " << slug << "; add one with: Manager config scan add <dir> <org>\n";
		return 1;
	}
	int rc = 0;
	for(const Package* p : targets) {
		String upp = AppendFileName(AppendFileName(repo, p->path), p->title + ".upp");
		String err;
		if(ManagerWriteUpp(upp, p->description, p->color, err))
			Cout() << "synced " << p->title << " -> " << upp << "\n";
		else {
			Cerr() << "Manager: " << p->title << ": " << err << "\n";
			rc = 1;
		}
	}
	return rc;
}

END_UPP_NAMESPACE
