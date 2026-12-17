#ifndef _ManagerREPL_ManagerREPL_h_
#define _ManagerREPL_ManagerREPL_h_

#include <Core/Core.h>
#include <Core/Repl/Repl.h>
#include <Manager/Manager.h>

using namespace Upp;

// Interactive console over the Manager CLI.
//
// Session context: `set project|phase|task <num>` selects the current project, phase and
// task, so later commands need not repeat them. Numbers are: project = position in the
// numbered `list project` output; phase and task = their sequence number.
//   set {project,p} <num|slug|title>     unset {project,p}
//   set {phase,ph} <num|title>           unset {phase,ph}
//   set {task,t} <num>                   unset {task,t}
// Shortcuts: s = set, u = unset, l = list. Explicit CLI forms still work without context.
class ManagerRepl {
public:
	typedef ManagerRepl CLASSNAME;

	ManagerRepl();

	bool Load(String& err);
	void Run();

	// Executes one tokenized command; returns the process-style exit code.
	int  Execute(const Vector<String>& argv);

	// Splits a line into tokens. Quoted strings are single tokens; '/' stays part of a token.
	static Vector<String> Tokenize(const String& line, bool& valid);

private:
	struct Context {
		String project;   // slug, empty = none
		int    phase = 0; // phase seq, 0 = none
		int    task = 0;  // task seq, 0 = none
	};

	void OnLine(const String& line);
	// Projects sorted by slug: the numbers shown by list project and used by set project.
	Vector<const Project*> SortedProjects() const;
	void UpdatePrompt();
	void ShowHelp();

	int  CmdContext(bool set, const String& kind, const Vector<String>& args);
	int  CmdList(const String& kind, const Vector<String>& args);
	int  CmdListOpen();
	int  CmdPrint(const String& kind, const Vector<String>& args);
	int  CmdAddRemove(bool add, const String& kind, const Vector<String>& args);
	int  CmdSetField(const String& kind, const Vector<String>& args);

	ManagerStore store;
	ReplSession  repl;
	Context      ctx;
};

#endif
