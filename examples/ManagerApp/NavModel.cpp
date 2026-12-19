#include "NavModel.h"

String ManagerNav::OrgOf(const String& slug)
{
	int slash = slug.Find('/');
	return slash < 0 ? String() : slug.Left(slash);
}

String ManagerNav::RepoOf(const String& slug)
{
	int slash = slug.Find('/');
	return slash < 0 ? slug : slug.Mid(slash + 1);
}

static int PriorityOfPackage(const Package& p)
{
	return ManagerPackageScore(p);
}

Vector<NavNode> ManagerNav::Children() const
{
	Vector<NavNode> r;
	if(stack.IsEmpty()) {
		Vector<String> orgs;
		for(const Project& p : store.Projects()) {
			String o = OrgOf(p.slug);
			bool seen = false;
			for(const String& x : orgs)
				if(x == o) seen = true;
			if(!seen)
				orgs.Add(o);
		}
		Sort(orgs);
		for(const String& o : orgs) {
			NavNode n;
			n.kind = NavNode::ORG;
			n.label = o;
			int count = 0;
			for(const Project& p : store.Projects())
				if(OrgOf(p.slug) == o) count++;
			n.info = AsString(count) + " repos";
			r.Add(pick(n));
		}
		return r;
	}

	const NavNode& top = stack.Top();
	switch(top.kind) {
	case NavNode::ORG:
		for(const Project& p : store.Projects()) {
			if(OrgOf(p.slug) != top.label)
				continue;
			NavNode n;
			n.kind = NavNode::REPO;
			n.slug = p.slug;
			n.label = RepoOf(p.slug);
			n.info = p.status;
			r.Add(pick(n));
		}
		break;
	case NavNode::REPO: {
		NavNode ph;
		ph.kind = NavNode::SECTION;
		ph.slug = top.slug;
		ph.label = "Phases";
		ph.info = AsString(store.PhasesFor(top.slug).GetCount());
		r.Add(pick(ph));
		NavNode pk;
		pk.kind = NavNode::SECTION;
		pk.slug = top.slug;
		pk.label = "Packages";
		pk.info = AsString(store.PackagesFor(top.slug).GetCount());
		r.Add(pick(pk));
		break;
	}
	case NavNode::SECTION:
		if(top.label == "Phases") {
			for(const Phase* ph : store.PhasesFor(top.slug)) {
				NavNode n;
				n.kind = NavNode::PHASE;
				n.slug = top.slug;
				n.seq = ph->seq;
				n.label = Format("ph%d %s", ph->seq, ph->title);
				n.info = AsString(store.TasksForPhase(top.slug, ph->seq).GetCount()) + " tasks";
				r.Add(pick(n));
			}
		}
		else {
			Vector<const Package*> v = store.PackagesFor(top.slug);
			Sort(v, [](const Package* a, const Package* b) {
				int sa = PriorityOfPackage(*a), sb = PriorityOfPackage(*b);
				if(sa != sb) return sa < sb;
				return a->title < b->title;
			});
			for(const Package* p : v) {
				NavNode n;
				n.kind = NavNode::PACKAGE;
				n.slug = top.slug;
				n.title = p->title;
				n.label = p->title;
				n.info = Format("s%d", PriorityOfPackage(*p));
				r.Add(pick(n));
			}
		}
		break;
	case NavNode::PHASE:
		for(const Task* t : store.TasksForPhase(top.slug, top.seq)) {
			NavNode n;
			n.kind = NavNode::TASK;
			n.slug = top.slug;
			n.seq = t->seq;
			n.label = Format("#%d %s", t->seq, t->title);
			n.info = t->status + " · " + t->participation;
			r.Add(pick(n));
		}
		break;
	default:
		break;
	}
	return r;
}

bool ManagerNav::Enter(const NavNode& n)
{
	if(n.kind == NavNode::TASK || n.kind == NavNode::PACKAGE || n.kind == NavNode::UP)
		return false;
	stack.Add(n);
	return true;
}

bool ManagerNav::Up()
{
	if(stack.IsEmpty())
		return false;
	stack.Drop();
	return true;
}

String ManagerNav::PathText() const
{
	Vector<String> seg;
	seg.Add("Manager");
	for(const NavNode& n : stack)
		seg.Add(n.label);
	if(seg.GetCount() > 3)
		seg.Remove(0, seg.GetCount() - 3);   // narrow TUI: keep the last segments
	return Join(seg, " > ");
}

String ManagerNav::Detail(const NavNode& n) const
{
	switch(n.kind) {
	case NavNode::ORG:
		return "Organisation: " + n.label;
	case NavNode::REPO: {
		const Project* p = store.FindProject(n.slug);
		if(!p) return n.slug;
		return Format("Project: %s\nStatus: %s\nStrategy: %s%s\n%s", p->slug, p->status,
		              ManagerScaleText(false, p->strategy),
		              p->strategy_note.IsEmpty() ? String() : "  (" + p->strategy_note + ")",
		              p->description);
	}
	case NavNode::SECTION:
		return n.label + " of " + n.slug + "\nUse Enter to open.";
	case NavNode::PHASE: {
		const Phase* ph = store.FindPhase(n.slug, n.seq);
		String s = ph ? Format("Phase %d: %s\n", ph->seq, ph->title) : String();
		for(const Task* t : store.TasksForPhase(n.slug, n.seq))
			s << Format("  #%d [%s] %s\n", t->seq, t->status, t->title);
		return s;
	}
	case NavNode::TASK: {
		const Task* t = store.FindTask(n.slug, n.seq);
		if(!t) return String();
		return Format("Task #%d: %s\nStatus: %s\nHuman participation: %s\nUrgency: %s%s\n\n%s\n\nInstructions:\n%s\n\nResult:\n%s",
		              t->seq, t->title, t->status, t->participation,
		              ManagerScaleText(true, t->urgency),
		              t->urgency_note.IsEmpty() ? String() : "  (" + t->urgency_note + ")",
		              t->description, t->instructions, t->result);
	}
	case NavNode::PACKAGE: {
		const Package* p = store.FindPackage(n.slug, n.title);
		if(!p) return String();
		return Format("Package: %s\nPath: %s\nColour: %s\nStatus: %s\nUrgency: %s%s\nStrategy: %s%s\n\n%s",
		              p->title, p->path, p->color.IsEmpty() ? String("(none)") : p->color, p->status,
		              ManagerScaleText(true, p->urgency),
		              p->urgency_note.IsEmpty() ? String() : "  (" + p->urgency_note + ")",
		              ManagerScaleText(false, p->strategy),
		              p->strategy_note.IsEmpty() ? String() : "  (" + p->strategy_note + ")",
		              p->description);
	}
	default:
		return String();
	}
}

bool ManagerNav::SetTaskStatus(const NavNode& n, const String& status)
{
	if(n.kind != NavNode::TASK) return false;
	const Task* t = store.FindTask(n.slug, n.seq);
	if(!t) return false;
	Vector<String> args;
	args << t->project << AsString(t->phase_seq) << AsString(t->seq) << "status" << status;
	return CmdSetTask(store, args, true) == 0 && store.LoadAll();
}

bool ManagerNav::SetTaskUrgency(const NavNode& n, int urgency)
{
	if(n.kind != NavNode::TASK || urgency < 1 || urgency > 5) return false;
	const Task* t = store.FindTask(n.slug, n.seq);
	if(!t) return false;
	Vector<String> args;
	args << t->project << AsString(t->phase_seq) << AsString(t->seq) << "urgency" << AsString(urgency);
	return CmdSetTask(store, args, true) == 0 && store.LoadAll();
}

bool ManagerNav::SetTaskResult(const NavNode& n, const String& result)
{
	if(n.kind != NavNode::TASK) return false;
	const Task* t = store.FindTask(n.slug, n.seq);
	if(!t) return false;
	Vector<String> args;
	args << t->project << AsString(t->phase_seq) << AsString(t->seq) << "result" << result;
	return CmdSetTask(store, args, true) == 0 && store.LoadAll();
}

bool ManagerNav::SetTaskParticipation(const NavNode& n, const String& value)
{
	if(n.kind != NavNode::TASK || !IsValidTaskParticipation(value)) return false;
	const Task* t = store.FindTask(n.slug, n.seq);
	if(!t) return false;
	Vector<String> args;
	args << t->project << AsString(t->phase_seq) << AsString(t->seq) << "participation" << value;
	return CmdSetTask(store, args, true) == 0 && store.LoadAll();
}

bool ManagerNav::SetPackageScale(const NavNode& n, bool strategy, int value)
{
	if(n.kind != NavNode::PACKAGE || value < 1 || value > 5) return false;
	const Package* p = store.FindPackage(n.slug, n.title);
	if(!p) return false;
	Package copy = *p;
	if(strategy) copy.strategy = value;
	else copy.urgency = value;
	return store.SavePackage(copy);
}

bool ManagerNav::SetPackageStatus(const NavNode& n, const String& status)
{
	if(n.kind != NavNode::PACKAGE) return false;
	const Package* p = store.FindPackage(n.slug, n.title);
	if(!p) return false;
	Package copy = *p;
	copy.status = status;
	return store.SavePackage(copy);
}

bool ManagerNav::SetProjectStrategy(const String& slug, int value)
{
	if(value < 1 || value > 5) return false;
	const Project* p = store.FindProject(slug);
	if(!p) return false;
	Project copy = *p;
	copy.strategy = value;
	return store.SaveProject(copy) && store.LoadAll();
}
