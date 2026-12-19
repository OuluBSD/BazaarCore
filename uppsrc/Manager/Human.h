#ifndef _Manager_Human_h_
#define _Manager_Human_h_

// Human-input records: every human message is stored verbatim as its own
// record under <root>/human-input/, not inside a project. Records link to any
// number of projects (org/repo), phases (org/repo#seq) and tasks (org/repo#seq).

struct ManagerHumanLink : Moveable<ManagerHumanLink> {
	String kind;   // project | phase | task
	String ref;    // canonical: org/repo or org/repo#seq
	void Jsonize(JsonIO& json) { json("kind", kind)("ref", ref); }
};

struct ManagerHumanRecord : Moveable<ManagerHumanRecord> {
	String id;
	String created;
	String text;
	Vector<ManagerHumanLink> links;
	void Jsonize(JsonIO& json) { json("id", id)("created", created)("text", text)("links", links); }
};

int CmdHuman(ManagerStore& store, const Vector<String>& args);

// Read access for the GUI/TUI views. Ids are sorted; a record that cannot be read is skipped by Load.
Vector<String> ManagerHumanIds(const ManagerStore& store);
bool ManagerHumanLoad(const ManagerStore& store, const String& id, ManagerHumanRecord& r);

#endif
