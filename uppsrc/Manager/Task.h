#ifndef _Manager_Task_h_
#define _Manager_Task_h_

struct Project : Moveable<Project> {
	String title;
	String description;
	String status;              // open, active, archived (free-form)
	String slug;                // filesystem-safe slug; also directory name
	String org;                 // organization, or "personal"
	int    strategy = 0;        // 1-5 strategic weight, 1 = most important; 0 = unset (counts as 3)
	String strategy_note;       // optional explanation of the strategy number

	void Jsonize(JsonIO& jio);
};

struct RoadmapVersion : Moveable<RoadmapVersion> {
	String project;
	String major;
	String minor_group;
	String minor;
	Vector<int> tasks;          // task sequence numbers in checklist
	Vector<int> completed;      // completed task sequence numbers

	String Key() const { return major + "." + minor_group + "." + minor; }
	void Jsonize(JsonIO& jio);
};

struct Phase : Moveable<Phase> {
	int    seq = 0;             // 1-based, per-project sequence
	String project;             // owning project slug
	String title;
	String description;
	String status;              // open, in-progress, done, blocked, cancelled (free-form)
	String slug;

	void Jsonize(JsonIO& jio);
};

struct Task : Moveable<Task> {
	int    seq = 0;             // 1-based, per-project sequence
	String project;             // owning project slug
	int    phase_seq = 0;       // required owning phase seq within project
	String title;
	String description;
	String details;
	String instructions;        // planner -> worker: what to do
	String result;              // worker -> planner: outcome + verification evidence
	String status;              // open, in-progress, done, blocked, cancelled (free-form)
	int    link_next_task = 0;  // seq of next task within project; 0 = none
	int    urgency = 0;         // 1-5 urgency, 1 = most urgent; 0 = unset (counts as 3)
	String urgency_note;        // optional explanation of the urgency number
	String participation = "agent-doable"; // legacy compatibility default, not an inferred classification
	String slug;

	void Jsonize(JsonIO& jio);
};

String ManagerSlugify(const String& title);

// A package is one U++ package (<title>/<title>.upp) inside a project's repository.
// path is the directory that contains the .upp file, relative to the repo root.
struct Package : Moveable<Package> {
	String title;               // package name = directory name = .upp base name
	String project;             // owning project slug (org/repo or personal/repo)
	String path;                // directory containing <title>.upp, relative to repo root
	String description;         // from the .upp description line, text before the colour
	String color;               // "R,G,B" from the .upp description line, may be empty
	String status;              // free-form
	int    urgency = 0;         // 1-5, 0 = unset (counts as 3)
	String urgency_note;
	int    strategy = 0;       // 1-5, 0 = unset (counts as 3)
	String strategy_note;

	void Jsonize(JsonIO& jio);
};

// Priority score for `list open`: lower = do sooner. Equals urgency + strategy, with unset counting as 3.
int ManagerPriorityScore(const Project& p, const Task& t);

// Urgency and strategy are 1-5 (1 = most urgent / most important). Unset (0) counts as ManagerDefaultScale.
const int ManagerDefaultScale = 3;
int    ManagerEffectiveScale(int v);                 // v if 1-5, else ManagerDefaultScale
String ManagerScaleText(bool urgency, int v);        // "3/5 (1=most urgent)"; adds " [default]" when unset
bool IsValidTaskParticipation(const String& value);

#endif
