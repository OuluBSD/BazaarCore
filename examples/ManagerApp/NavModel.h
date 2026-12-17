#ifndef _ManagerApp_NavModel_h_
#define _ManagerApp_NavModel_h_

#include <Manager/Manager.h>

using namespace Upp;

// Navigation model: no Ctrl here, so it can be unit-tested headless.
// Levels: organisation -> repository -> {Phases, Packages} -> phase -> task.

struct NavNode : Moveable<NavNode> {
	enum Kind { UP, ORG, REPO, SECTION, PHASE, TASK, PACKAGE };
	int    kind = UP;
	String label;    // shown in the list
	String info;     // second column
	String slug;     // project slug (REPO, SECTION, PHASE, TASK, PACKAGE)
	int    seq = 0;  // phase seq or task seq
	String title;    // package title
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

	static String OrgOf(const String& slug);
	static String RepoOf(const String& slug);

private:
	ManagerStore&        store;
	Vector<NavNode>      stack;
};

#endif
