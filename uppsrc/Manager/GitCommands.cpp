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

// Build a git command line that operates on the configured data root, so the
// git commands manage the Plans repository regardless of the caller's CWD.
String GitCmd(const String& root, const String& cmd) {
	String quoted = root;
	quoted.Replace("\"", "\\\"");
	return "git -C \"" + quoted + "\" " + cmd;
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
	ShellResult r = RunQuiet(GitCmd(root, "status --porcelain -uall"));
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

bool ParseVisibility(ManagerStore& store, const Vector<String>& args, String& root, Vector<String>& extra) {
	String visibility;
	for(int i = 0; i < args.GetCount(); i++) {
		String arg = args[i];
		if(arg == "--visibility") {
			if(++i >= args.GetCount()) { Cerr() << "Manager: --visibility requires private or public\n"; return false; }
			visibility = args[i];
		}
		else if(arg.StartsWith("--visibility=")) visibility = arg.Mid(13);
		else extra.Add(arg);
	}
	if(visibility != "private" && visibility != "public") {
		Cerr() << "Manager: git requires --visibility private|public\n";
		return false;
	}
	root = store.RootDirForVisibility(visibility);
	return true;
}

} // namespace

int CmdGitCommit(ManagerStore& store, const Vector<String>& args) {
	String root;
	Vector<String> extra;
	if(!ParseVisibility(store, args, root, extra)) return 1;
	if(!extra.IsEmpty()) {
		Cerr() << "Manager: git commit does not accept extra arguments\n";
		return 1;
	}
	// verify the configured root is inside a git work tree
	ShellResult inside = RunQuiet(GitCmd(root, "rev-parse --is-inside-work-tree"));
	if(inside.rc != 0 || inside.out.Find("true") < 0) {
		Cerr() << "Manager: selected root is not inside a git repository: " << root << "\n";
		return 1;
	}

	// refuse to commit when there is nothing to stage
	ShellResult pending = RunQuiet(GitCmd(root, "status --porcelain -uall"));
	if(pending.rc != 0) {
		Cerr() << "Manager: git status failed\n";
		return 1;
	}
	if(pending.out.IsEmpty()) {
		Cout() << "Manager: no changes to commit in " << root << "\n";
		return 0;
	}

	String summary = SummarizeChanges(root);
	String msg = "Manager: " + summary;

	// stage all changes in the configured root
	if(RunShell(GitCmd(root, "add -A")) != 0) {
		Cerr() << "Manager: git add failed\n";
		return 1;
	}

	// build commit command with proper shell quoting for the message
	String quoted = msg;
	quoted.Replace("\"", "\\\"");
	String commit_cmd = GitCmd(root, "commit -m \"" + quoted + "\"");
	if(RunShell(commit_cmd) != 0) {
		Cerr() << "Manager: git commit failed\n";
		return 1;
	}
	return 0;
}

int CmdGitPull(ManagerStore& store, const Vector<String>& args) {
	String root;
	Vector<String> extra_args;
	if(!ParseVisibility(store, args, root, extra_args)) return 1;
	String extra;
	for(const auto& a : extra_args) {
		if(!extra.IsEmpty()) extra << " ";
		extra << a;
	}
	String cmd = GitCmd(root, "pull");
	if(!extra.IsEmpty()) cmd << " " << extra;
	return RunShell(cmd);
}

int CmdGitPush(ManagerStore& store, const Vector<String>& args) {
	String root;
	Vector<String> extra_args;
	if(!ParseVisibility(store, args, root, extra_args)) return 1;
	String extra;
	for(const auto& a : extra_args) {
		if(!extra.IsEmpty()) extra << " ";
		extra << a;
	}
	String cmd = GitCmd(root, "push");
	if(!extra.IsEmpty()) cmd << " " << extra;
	return RunShell(cmd);
}

END_UPP_NAMESPACE
