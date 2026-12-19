#ifndef _Manager_Human_h_
#define _Manager_Human_h_

// Human-input records: every human message is stored verbatim as its own
// record under <root>/human-input/, not inside a project. Records link to any
// number of projects (org/repo), phases (org/repo#seq) and tasks (org/repo#seq).

int CmdHuman(ManagerStore& store, const Vector<String>& args);

#endif
