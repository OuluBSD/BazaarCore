#ifndef _ManagerApp_NavModel_h_
#define _ManagerApp_NavModel_h_

#include <Manager/Manager.h>

using namespace Upp;

// Navigation model: no Ctrl here, so it can be unit-tested headless.
// Levels: organisation -> repository -> {Phases, Packages} -> phase -> task.

struct NavNode : Moveable<NavNode> {
	// MEMORY_RECORD is a leaf like TASK/PACKAGE; the "#personal" slug marks the
	// root-level personal-memory scope, other slugs are project scopes.
	enum Kind { UP, ORG, REPO, SECTION, PHASE, TASK, PACKAGE, MEMORY_RECORD };
	int    kind = UP;
	String label;    // shown in the list
	String info;     // second column
	String slug;     // project slug (REPO, SECTION, PHASE, TASK, PACKAGE, MEMORY_RECORD)
	int    seq = 0;  // phase seq or task seq
	String title;    // package title or memory record name
};

class ManagerNav {
public:
	explicit ManagerNav(ManagerStore& s) : store(s) {}

	bool AtRoot() const { return stack.IsEmpty(); }
	void Reset() { stack.Clear(); }

	// Children of the current location (not including "..").
	Vector<NavNode> Children() const;

	// Descends into a container node. Leaves (TASK, PACKAGE) are not entered.
	bool Enter(const NavNode& n);
	bool Up();

	// Breadcrumb; keeps the last three segments when deep.
	String PathText() const;

	// Detail text for the pane next to the list.
	String Detail(const NavNode& n) const;

	// Task edits go through the Manager command API; package/project edits use the store.
	bool SetTaskStatus(const NavNode& n, const String& status);
	bool SetTaskUrgency(const NavNode& n, int urgency);
	bool SetTaskResult(const NavNode& n, const String& result);
	bool SetTaskParticipation(const NavNode& n, const String& value);
	bool SetPackageScale(const NavNode& n, bool strategy, int value);
	bool SetPackageStatus(const NavNode& n, const String& status);
	bool SetProjectStrategy(const String& slug, int value);

	// Memory scopes and operations (Seppo, 2026-12-25: the human antidote tool
	// side of the guarded store; every write goes through the library guards).
	static String PersonalScopeSlug() { return "#personal"; }
	// Per-org team memory: <bound-root>/user-memory of each org binding, listed as
	// a "Memory" section under its org (G3 F8 fix -- agent claims were unreachable here).
	static String OrgMemoryPrefix() { return "#orgmem:"; }
	static bool IsOrgMemorySlug(const String& slug) { return slug.Find(OrgMemoryPrefix()) == 0; }
	String MemoryDirForSlug(const String& slug) const;   // "" when unknown
	String CurrentMemoryDir() const;                     // scope of the current location
	String CurrentMemorySlug() const;                    // scope owner slug ("#personal" included)
	MemoryGuard GuardFor(const String& dir, const String& name) const;
	bool AddMemoryRecord(const String& dir, const String& name, const String& text,
	                     const Vector<String>& topics, String& error);
	bool EditMemoryRecord(const String& dir, const String& name, const String& text,
	                      const Vector<String>& answers, String& error);
	bool SetMemoryTopics(const String& dir, const String& name, const Vector<String>& topics,
	                     const Vector<String>& answers, String& error);
	bool DeleteMemoryRecord(const String& dir, const String& name);
	bool ProtectMemoryRecord(const String& dir, const String& name, int interval_secs,
	                         const Vector<MemoryQuestion>& questions, bool unprotect,
	                         const Vector<String>& answers, String& error);
	Vector<MemoryHit> SearchMemory(const String& dir, const String& query, const String& topic) const;
	MemoryReplaceResult ReplaceMemoryAll(const String& dir, const String& find, const String& replace,
	                                     bool apply, const Vector<String>& answers);

	static String OrgOf(const String& slug);
	static String RepoOf(const String& slug);

private:
	String OrgMemoryDirFor(const String& org) const;   // <bound root>/user-memory or ""
	ManagerStore&        store;
	Vector<NavNode>      stack;
};

#endif
