#include "Manager.h"

NAMESPACE_UPP

void Project::Jsonize(JsonIO& jio) {
	jio("title", title)
	   ("description", description)
	   ("status", status)
	   ("slug", slug)
	   ("org", org)
	   ("strategy", strategy)
	   ("strategy_note", strategy_note)
	   ;
}

void RoadmapVersion::Jsonize(JsonIO& jio) {
	jio("project", project)("major", major)("minor_group", minor_group)
	   ("minor", minor)("tasks", tasks)("completed", completed);
}

void Phase::Jsonize(JsonIO& jio) {
	jio("seq", seq)
	   ("project", project)
	   ("title", title)
	   ("description", description)
	   ("status", status)
	   ("slug", slug)
	   ;
}

void Task::Jsonize(JsonIO& jio) {
	jio("seq", seq)
	   ("project", project)
	   ("phase_seq", phase_seq)
	   ("title", title)
	   ("description", description)
	   ("details", details)
	   ("instructions", instructions)
	   ("result", result)
	   ("status", status)
	   ("link_next_task", link_next_task)
	   ("urgency", urgency)
	   ("urgency_note", urgency_note)
	   ("participation", participation)
	   ("slug", slug)
	   ;
	if(participation.IsEmpty())
		participation = "agent-doable"; // compatibility default for legacy JSON
}

void Package::Jsonize(JsonIO& jio) {
	jio
	   ("title", title)
	   ("project", project)
	   ("path", path)
	   ("description", description)
	   ("color", color)
	   ("status", status)
	   ("urgency", urgency)
	   ("urgency_note", urgency_note)
	   ("strategy", strategy)
	   ("strategy_note", strategy_note)
	   ;
}

int ManagerEffectiveScale(int v) {
	return (v >= 1 && v <= 5) ? v : ManagerDefaultScale;
}

String ManagerScaleText(bool urgency, int v) {
	String s = Format("%d/5 (%s)", ManagerEffectiveScale(v), urgency ? "1=most urgent" : "1=most important");
	if(!(v >= 1 && v <= 5)) s += " [default]";
	return s;
}

int ManagerPriorityScore(const Project& p, const Task& t) {
	return ManagerEffectiveScale(t.urgency) + ManagerEffectiveScale(p.strategy);
}

bool IsValidTaskParticipation(const String& value) {
	return value == "agent-doable" || value == "human-operator-required" || value == "human-only";
}

String ManagerSlugify(const String& title) {
	String out;
	bool last_dash = false;
	for(int i = 0; i < title.GetCount(); i++) {
		int c = title[i];
		if((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
			out.Cat(c);
			last_dash = false;
		}
		else if(c >= 'A' && c <= 'Z') {
			out.Cat(c - 'A' + 'a');
			last_dash = false;
		}
		else {
			if(!last_dash && !out.IsEmpty()) {
				out.Cat('-');
				last_dash = true;
			}
		}
	}
	// strip trailing dash
	while(out.GetCount() && out[out.GetCount() - 1] == '-')
		out.Trim(out.GetCount() - 1);
	if(out.IsEmpty())
		out = "untitled";
	return out;
}

END_UPP_NAMESPACE
