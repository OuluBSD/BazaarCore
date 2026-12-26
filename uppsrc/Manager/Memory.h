#ifndef _Manager_Memory_h_
#define _Manager_Memory_h_

// Memory records: named context reusable across sessions, kept in the Plans git
// repositories so several machines and instances share one truth (Seppo, 2026-12-25).
//
// Two scopes live under the configured root:
//   project memory  <root>/<org>/<repo>/memory/<hex-name>.json
//   personal memory <root>/user-memory/<hex-name>.json     (target name: "personal")
//
// Every write funnels through one guarded path. A record's policy -- a minimum edit
// interval plus a questionnaire whose answers must all be correct -- applies equally
// to humans and agents; a wrong answer extends a penalty window. Deletes stay
// unguarded so a poisoned clause can be erased fast; git history is the audit trail.
// Reads and deletes never consult the policy. Schema v1 files ({name,text}) load
// with the v2 fields at their defaults.

struct MemoryQuestion : Moveable<MemoryQuestion> {
	String question;
	String answer;
	void Jsonize(JsonIO& json) { json("question", question)("answer", answer); }
};

struct MemoryPolicy : Moveable<MemoryPolicy> {
	int    interval_secs = 0;             // minimum seconds between edits of this record
	Vector<MemoryQuestion> questions;     // editor must answer all, correctly
	int    penalty_until = 0;             // epoch secs; wrong answers push this out
	bool   protect = false;               // explicit marker shown in listings
	void Jsonize(JsonIO& json);
};

struct MemoryRecord : Moveable<MemoryRecord> {
	String name;
	String text;
	String author;        // last writer tag ("mgr", "SweAgentTui@host", ...)
	int    created = 0;   // epoch secs
	int    modified = 0;  // epoch secs
	Vector<String> topics;
	MemoryPolicy policy;
	void Jsonize(JsonIO& json);
};

// The outcome of asking whether an edit may happen now.
struct MemoryGuard {
	bool ok = true;
	int  wait_secs = 0;   // seconds left when refused by interval or penalty
	bool penalty = false; // true when the refusal comes from a wrong-answer penalty
};

// Applies the guard to `rec` at epoch `now` and checks `answers` (one entry per
// policy question, in order) when the record asks any. Missing answers refuse
// without penalty; supplied-but-wrong answers also mark a penalty window
// (max(interval, 300 s) from now) on the returned record via penalty_until.
MemoryGuard EvaluateMemoryEdit(MemoryRecord& rec, const Vector<String>& answers, int now);

int  MemoryNowEpoch();

// The directory of a memory scope: "personal"/"user" -> <root>/user-memory,
// otherwise the project slug is resolved and <root>/<org>/<repo>/memory returned.
// "" when neither matches.
String MemoryScopeDir(ManagerStore& store, const String& target);

// Raw record IO (no guards). File names hex-encode the record name so arbitrary
// names never become path components.
String MemoryFileName(const String& name);
bool   MemoryLoadRecord(MemoryRecord& rec, const String& path);
bool   MemorySaveRecord(const MemoryRecord& rec, const String& path);

// Scoped operations. All mutating operations take `author` for the record stamp
// and `now` for guard evaluation (pass MemoryNowEpoch() in production).
Vector<MemoryRecord> MemoryListScope(const String& dir);
bool                 MemoryGet(const String& dir, const String& name, MemoryRecord& out);

struct MemoryWriteResult {
	bool   ok = false;
	bool   created = false;   // true when the record did not exist before
	String error;             // refusal reason for the UI / CLI
	MemoryGuard guard;
};

// Create-or-update one record through the guard. `answers` feeds the questionnaire
// of an existing protected record. Editing a nonexistent name always creates.
// `topics` (when given) replaces the record's topic list -- entries are trimmed,
// empties dropped; passing nullptr leaves the stored topics untouched.
MemoryWriteResult MemorySet(const String& dir, const String& name, const String& text,
                            const String& author, const Vector<String>& answers, int now,
                            const Vector<String>* topics = nullptr);

// Unguarded: erasure must stay fast for the human antidote use case.
bool MemoryDelete(const String& dir, const String& name);

// Policy changes are themselves guarded edits: lowering a protection cannot be
// done by the agent that is barred by it (answers required like any edit).
MemoryWriteResult MemorySetPolicy(const String& dir, const String& name, const MemoryPolicy& policy,
                                  const String& author, const Vector<String>& answers, int now);

struct MemoryHit : Moveable<MemoryHit> {
	String          name;
	int             score = 0;
	Vector<String>  snippets;
};

// Case-insensitive substring search over name and text; `topic` ("" = any) filters.
Vector<MemoryHit> MemorySearch(const String& dir, const String& query, const String& topic,
                               int max_hits);

// Find-all/replace-all across a scope. With apply=false only the plan is returned;
// with apply=true every touched record goes through its own guard -- the first
// refusal stops the run and is reported in `error` (earlier records stay applied).
struct MemoryReplaceResult {
	bool             ok = false;
	Vector<String>   changes;   // one line per record: "name: n replacement(s)"
	String           error;
	int              applied = 0;
};
MemoryReplaceResult MemoryReplaceAll(const String& dir, const String& find, const String& replace,
                                     const String& author, bool apply,
                                     const Vector<String>& answers, int now);

// One-time import of <workspace>/.sweagent/memory/*.md notes into a scope
// (title = file stem, body = file content). Existing names are skipped, so the
// import is idempotent. Returns the number of imported records.
int  MemoryImportNotes(const String& source_ws, const String& dir, const String& author, int now);

// Creates a Plans root when missing: directories, git init, seeded README/AGENTS.
// Used by the startup flow when no repository is configured yet.
bool EnsurePlansRoot(const String& dir, String& error);

int CmdMemory(ManagerStore& store, const Vector<String>& args);

#endif