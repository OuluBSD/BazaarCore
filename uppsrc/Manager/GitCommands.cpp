#include "Manager.h"

NAMESPACE_UPP

namespace {

// Run a shell command, streaming output to Cout. Returns process exit code.
int RunShell(const String& cmd) {
	Cout() << "$ " << cmd << "\n";
	String out;
	int rc = Sys(cmd, out);
	if(!out.IsEmpty())
		Cout() << out;
	return rc;
}

// Run a shell command quietly and return {exit_code, stdout}.
struct ShellResult {
	int    rc;
	String out;
};

ShellResult RunQuiet(const String& cmd) {
	ShellResult r;
	r.rc = Sys(cmd, r.out);
	return r;
}

// Build a git command line that operates on one data root, so the git commands
// manage the Plans repository regardless of the caller's CWD.
static String GitCmdAt(const String& root, const String& cmd) {
	String quoted = root;
	quoted.Replace("\"", "\\\"");
	return "git -C \"" + quoted + "\" " + cmd;
}

// Every root whose projects the store can write to: the default root plus all
// bound-org roots, deduplicated. The git verbs walk this list so one command
// keeps all per-org Plans repositories consistent.
static Vector<String> AllRepoRoots(ManagerStore& store) {
	Vector<String> roots;
	roots.Add(store.RootDir());
	for(const ManagerOrgRoot& b : store.OrgRootBindings()) {
		bool dup = false;
		for(int i = 0; i < roots.GetCount(); i++)
			if(roots[i] == b.dir)
				dup = true;
		if(!dup)
			roots.Add(b.dir);
	}
	return roots;
}

// Human tag for commit messages when several repositories are committed at
// once: the org name when the root is bound to an org, else "(default)".
static String RootTag(ManagerStore& store, const String& root) {
	if(root == store.RootDir())
		return "(default)";
	for(const ManagerOrgRoot& b : store.OrgRootBindings())
		if(b.dir == root)
			return b.org;
	return GetFileTitle(root);
}

// Decode hex-encoded record names used by memory/ and threads/ files so the
// commit message shows readable names. Returns the input unchanged when it
// is not valid hex.
String DecodeRecordName(String base) {
	if(base.GetCount() % 2 != 0 || base.IsEmpty()) return base;
	for(int i = 0; i < base.GetCount(); i++) {
		int c = base[i];
		bool digit = c >= '0' && c <= '9';
		bool letter = (c >= 'a' && c <= 'f');
		if(!digit && !letter) return base;
	}
	String out;
	auto nibble = [](int c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
	for(int i = 0; i + 1 < base.GetCount(); i += 2)
		out.Cat(char(nibble(base[i]) * 16 + nibble(base[i + 1])));
	return out;
}

// Collect a short summary of pending changes in the root for the commit
// message. Falls back to "update Manager state" when git produces nothing
// usable. -uall expands untracked directories into individual untracked
// files; the default would otherwise collapse a fresh project tree into a
// lone "?? <org>/" entry and produce an empty summary on the first commit.
String SummarizeChanges(const String& root) {
	ShellResult r = RunQuiet(GitCmdAt(root, "status --porcelain -uall"));
	String status = r.out;
	if(r.rc != 0 || status.IsEmpty())
		return "update Manager state";

	Vector<String> added, modified, deleted;
	Vector<String> lines = Split(status, '\n', false);
	for(const String& ln : lines) {
		if(ln.GetCount() < 4) continue;
		String code = ln.Mid(0, 2);
		String path = TrimBoth(ln.Mid(3));
		// extract basename without extension for readability
		String base = GetFileName(path);
		if(base.EndsWith(".json")) base.Trim(base.GetCount() - 5);
		if(path.Find("/memory/") >= 0 || path.Find("/threads/") >= 0)
			base = DecodeRecordName(base);

		if(code.Find('?') >= 0 || code.Find('A') >= 0)      added.Add(base);
		else if(code.Find('D') >= 0)                         deleted.Add(base);
		else                                                 modified.Add(base);
	}

	String msg;
	auto join = [](const Vector<String>& v) {
		String s;
		for(int i = 0; i < v.GetCount(); i++) {
			if(i) s << ", ";
			s << v[i];
		}
		return s;
	};

	Vector<String> parts;
	if(!added.IsEmpty())    parts.Add("add " + join(added));
	if(!modified.IsEmpty()) parts.Add("update " + join(modified));
	if(!deleted.IsEmpty())  parts.Add("remove " + join(deleted));

	for(int i = 0; i < parts.GetCount(); i++) {
		if(i) msg << "; ";
		msg << parts[i];
	}
	if(msg.IsEmpty()) msg = "update Manager state";
	return msg;
}

} // namespace

// One repository's outcome during a multi-root sweep.
struct RepoOutcome : Moveable<RepoOutcome> {
	String dir;
	bool   committed = false;
	bool   skipped = false;   // not a git repository
	bool   failed = false;
};

static bool IsGitRepo(const String& root) {
	ShellResult inside = RunQuiet(GitCmdAt(root, "rev-parse --is-inside-work-tree"));
	return inside.rc == 0 && inside.out.Find("true") >= 0;
}

int CmdGitCommit(ManagerStore& store, const Vector<String>& args) {
	Vector<String> roots = AllRepoRoots(store);

	// The default root keeps its historical hard failure when it is not a git
	// repository; bound roots are skipped with a warning instead of aborting the
	// whole sweep (a half-migrated binding must not block the others).
	if(!IsGitRepo(roots[0])) {
		Cerr() << "Manager: configured root is not inside a git repository: "
		       << roots[0] << "\n";
		return 1;
	}

	Vector<RepoOutcome> outcomes;
	for(const String& root : roots) {
		RepoOutcome o;
		o.dir = root;
		outcomes.Add(o);
	}

	// Which repositories actually have changes? Committed separately so each
	// repository gets exactly one commit covering only its own data.
	Vector<int> dirty;
	for(int i = 0; i < roots.GetCount(); i++) {
		if(i > 0 && !IsGitRepo(roots[i])) {
			Cerr() << "Manager: bound root is not a git repository, skipping: " << roots[i] << "\n";
			outcomes[i].skipped = true;
			continue;
		}
		ShellResult pending = RunQuiet(GitCmdAt(roots[i], "status --porcelain -uall"));
		if(pending.rc != 0) {
			Cerr() << "Manager: git status failed in " << roots[i] << "\n";
			outcomes[i].failed = true;
			continue;
		}
		if(!pending.out.IsEmpty())
			dirty.Add(i);
	}
	if(dirty.IsEmpty()) {
		Cout() << "Manager: no changes to commit"
		       << (roots.GetCount() > 1 ? " in any bound repository" : (" in " + roots[0]))
		       << "\n";
		return 0;
	}

	int failures = 0;
	for(int k = 0; k < dirty.GetCount(); k++) {
		int i = dirty[k];
		String summary = SummarizeChanges(roots[i]);
		String msg = dirty.GetCount() > 1
			? "Manager [" + RootTag(store, roots[i]) + "]: " + summary
			: "Manager: " + summary;
		if(RunShell(GitCmdAt(roots[i], "add -A")) != 0) {
			Cerr() << "Manager: git add failed in " << roots[i] << "\n";
			outcomes[i].failed = true;
			failures++;
			continue;
		}
		String quoted = msg;
		quoted.Replace("\"", "\\\"");
		if(RunShell(GitCmdAt(roots[i], "commit -m \"" + quoted + "\"")) != 0) {
			Cerr() << "Manager: git commit failed in " << roots[i] << "\n";
			outcomes[i].failed = true;
			failures++;
			continue;
		}
		outcomes[i].committed = true;
	}
	for(int i = 0; i < outcomes.GetCount(); i++) {
		if(outcomes[i].committed)
			Cout() << "Manager: committed " << RootTag(store, outcomes[i].dir) << "\n";
	}
	return failures == 0 ? 0 : 1;
}

int CmdGitPull(ManagerStore& store, const Vector<String>& args) {
	String extra;
	for(const auto& a : args) {
		if(!extra.IsEmpty()) extra << " ";
		extra << a;
	}
	Vector<String> roots = AllRepoRoots(store);
	int failures = 0;
	for(int i = 0; i < roots.GetCount(); i++) {
		if(!IsGitRepo(roots[i])) {
			if(i == 0) {
				Cerr() << "Manager: configured root is not inside a git repository: "
				       << roots[0] << "\n";
				return 1;
			}
			Cerr() << "Manager: bound root is not a git repository, skipping: " << roots[i] << "\n";
			continue;
		}
		if(roots.GetCount() > 1)
			Cout() << "== " << RootTag(store, roots[i]) << ": " << roots[i] << "\n";
		String cmd = GitCmdAt(roots[i], "pull");
		if(!extra.IsEmpty()) cmd << " " << extra;
		if(RunShell(cmd) != 0)
			failures++;
	}
	return failures == 0 ? 0 : 1;
}

int CmdGitPush(ManagerStore& store, const Vector<String>& args) {
	String extra;
	for(const auto& a : args) {
		if(!extra.IsEmpty()) extra << " ";
		extra << a;
	}
	Vector<String> roots = AllRepoRoots(store);
	int failures = 0;
	for(int i = 0; i < roots.GetCount(); i++) {
		if(!IsGitRepo(roots[i])) {
			if(i == 0) {
				Cerr() << "Manager: configured root is not inside a git repository: "
				       << roots[0] << "\n";
				return 1;
			}
			Cerr() << "Manager: bound root is not a git repository, skipping: " << roots[i] << "\n";
			continue;
		}
		if(roots.GetCount() > 1)
			Cout() << "== " << RootTag(store, roots[i]) << ": " << roots[i] << "\n";
		String cmd = GitCmdAt(roots[i], "push");
		if(!extra.IsEmpty()) cmd << " " << extra;
		if(RunShell(cmd) != 0)
			failures++;
	}
	return failures == 0 ? 0 : 1;
}

END_UPP_NAMESPACE
