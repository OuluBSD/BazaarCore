#include "NavModel.h"

#include <time.h>

namespace {

// Human-readable epoch stamp for the detail pane ("-" before the first edit).
String EpochText(int epoch)
{
	if(epoch <= 0)
		return "-";
	time_t t = (time_t)epoch;
	struct tm *lt = localtime(&t);
	if(!lt)
		return AsString(epoch);
	char buf[32];
	strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", lt);
	return buf;
}

// Second column of a memory row: protection marker and topics.
String MemoryRowInfo(const MemoryRecord& rec)
{
	String s;
	if(rec.policy.protect || rec.policy.interval_secs > 0 || !rec.policy.questions.IsEmpty()) {
		s = "[protected";
		if(rec.policy.penalty_until > MemoryNowEpoch())
			s += ", penalized";
		s += "]";
	}
	if(!rec.topics.IsEmpty()) {
		if(!s.IsEmpty())
			s += " ";
		s += Join(rec.topics, ",");
	}
	if(s.IsEmpty())
		s = EpochText(rec.modified);
	return s;
}

}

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
		// Bound orgs with zero projects were invisible before (orgs derived purely from
		// projects) -- surface them too so a fresh binding is navigable at once.
		for(const ManagerOrgRoot& b : store.OrgRootBindings()) {
			bool seen = false;
			for(const String& x : orgs)
				if(x == b.org) seen = true;
			if(!seen && !b.org.IsEmpty() && !b.dir.IsEmpty())
				orgs.Add(b.org);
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
		NavNode personal;
		personal.kind = NavNode::SECTION;
		personal.slug = PersonalScopeSlug();
		personal.label = "Personal memory";
		personal.info = AsString(MemoryListScope(MemoryDirForSlug(personal.slug)).GetCount()) + " records";
		r.Add(pick(personal));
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
		// Team memory of the org's bound root (F8): same "Memory" section shape the
		// repo level uses, slug carries the org so every memory path resolves it.
		if(!OrgMemoryDirFor(top.label).IsEmpty()) {
			NavNode mem;
			mem.kind = NavNode::SECTION;
			mem.slug = OrgMemoryPrefix() + top.label;
			mem.label = "Memory";
			mem.info = AsString(MemoryListScope(OrgMemoryDirFor(top.label)).GetCount()) + " records";
			r.Add(pick(mem));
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
		NavNode mem;
		mem.kind = NavNode::SECTION;
		mem.slug = top.slug;
		mem.label = "Memory";
		mem.info = AsString(MemoryListScope(MemoryDirForSlug(top.slug)).GetCount()) + " records";
		r.Add(pick(mem));
		break;
	}
	case NavNode::SECTION:
		if(top.slug == PersonalScopeSlug()) {
			for(const MemoryRecord& rec : MemoryListScope(MemoryDirForSlug(top.slug))) {
				NavNode n;
				n.kind = NavNode::MEMORY_RECORD;
				n.slug = top.slug;
				n.title = rec.name;
				n.label = rec.name;
				n.info = MemoryRowInfo(rec);
				r.Add(pick(n));
			}
		}
		else if(top.label == "Memory") {
			for(const MemoryRecord& rec : MemoryListScope(MemoryDirForSlug(top.slug))) {
				NavNode n;
				n.kind = NavNode::MEMORY_RECORD;
				n.slug = top.slug;
				n.title = rec.name;
				n.label = rec.name;
				n.info = MemoryRowInfo(rec);
				r.Add(pick(n));
			}
		}
		else if(top.label == "Phases") {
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
	if(n.kind == NavNode::TASK || n.kind == NavNode::PACKAGE || n.kind == NavNode::MEMORY_RECORD ||
	   n.kind == NavNode::UP)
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
	case NavNode::MEMORY_RECORD: {
		String dir = MemoryDirForSlug(n.slug);
		MemoryRecord rec;
		if(dir.IsEmpty() || !MemoryGet(dir, n.title, rec))
			return n.title + "\nThis record could not be read.";
		String policy_line = "unprotected";
		if(rec.policy.protect || rec.policy.interval_secs > 0 || !rec.policy.questions.IsEmpty()) {
			policy_line = Format("protected: min interval %d s, %d question(s)",
			                     rec.policy.interval_secs, rec.policy.questions.GetCount());
			if(rec.policy.penalty_until > MemoryNowEpoch())
				policy_line << ", penalized until " << EpochText(rec.policy.penalty_until);
		}
		String topics = rec.topics.IsEmpty() ? String("(none)") : Join(rec.topics, ", ");
		String scope_label = n.slug == PersonalScopeSlug() ? String("personal")
                           : IsOrgMemorySlug(n.slug) ? String("team memory of ") + n.slug.Mid(OrgMemoryPrefix().GetLength())
                           : n.slug;
		return Format("%s   [%s]\nAuthor: %s\nCreated: %s\nModified: %s\nTopics: %s\nPolicy: %s\n\n%s",
		              rec.name, scope_label,
		              rec.author.IsEmpty() ? "(unknown)" : rec.author,
		              EpochText(rec.created), EpochText(rec.modified), topics, policy_line, rec.text);
	}
	default:
		return String();
	}
}

String ManagerNav::OrgMemoryDirFor(const String& org) const
{
	for(const ManagerOrgRoot& b : store.OrgRootBindings())
		if(b.org == org && !b.dir.IsEmpty())
			return AppendFileName(b.dir, "user-memory");
	return String();
}

String ManagerNav::MemoryDirForSlug(const String& slug) const
{
	if(slug == PersonalScopeSlug())
		return AppendFileName(store.RootDir(), "user-memory");
	if(IsOrgMemorySlug(slug))
		return OrgMemoryDirFor(slug.Mid(OrgMemoryPrefix().GetLength()));
	return MemoryScopeDir(store, slug);
}

String ManagerNav::CurrentMemoryDir() const
{
	if(stack.IsEmpty())
		return String();
	const NavNode& top = stack.Top();
	switch(top.kind) {
	case NavNode::SECTION:
		if(top.slug == PersonalScopeSlug() || top.label == "Memory")
			return MemoryDirForSlug(top.slug);
		return String();
	case NavNode::MEMORY_RECORD:
		return MemoryDirForSlug(top.slug);
	default:
		return String();
	}
}

String ManagerNav::CurrentMemorySlug() const
{
	if(stack.IsEmpty())
		return String();
	const NavNode& top = stack.Top();
	switch(top.kind) {
	case NavNode::SECTION:
		if(top.slug == PersonalScopeSlug() || top.label == "Memory")
			return top.slug;
		return String();
	case NavNode::MEMORY_RECORD:
		return top.slug;
	default:
		return String();
	}
}

MemoryGuard ManagerNav::GuardFor(const String& dir, const String& name) const
{
	MemoryRecord rec;
	if(dir.IsEmpty() || !MemoryGet(dir, name, rec))
		return MemoryGuard();
	// EvaluateMemoryEdit may mark a penalty on the probe copy; discard it.
	return EvaluateMemoryEdit(rec, Vector<String>(), MemoryNowEpoch());
}

bool ManagerNav::AddMemoryRecord(const String& dir, const String& name, const String& text,
                                 const Vector<String>& topics, String& error)
{
	if(dir.IsEmpty() || name.IsEmpty()) {
		error = "empty scope or name";
		return false;
	}
	MemoryRecord existing;
	if(MemoryGet(dir, name, existing)) {
		error = "record already exists: " + name;
		return false;
	}
	MemoryWriteResult r = MemorySet(dir, name, text, "ManagerApp", Vector<String>(),
	                                MemoryNowEpoch(), &topics);
	error = r.error;
	return r.ok;
}

bool ManagerNav::EditMemoryRecord(const String& dir, const String& name, const String& text,
                                  const Vector<String>& answers, String& error)
{
	if(dir.IsEmpty()) {
		error = "not in a memory scope";
		return false;
	}
	MemoryWriteResult r = MemorySet(dir, name, text, "ManagerApp", answers, MemoryNowEpoch());
	error = r.error;
	return r.ok;
}

// Topics are metadata but the write still goes through the guard like any edit.
bool ManagerNav::SetMemoryTopics(const String& dir, const String& name, const Vector<String>& topics,
                                 const Vector<String>& answers, String& error)
{
	if(dir.IsEmpty()) {
		error = "not in a memory scope";
		return false;
	}
	MemoryRecord rec;
	if(!MemoryGet(dir, name, rec)) {
		error = "record not found: " + name;
		return false;
	}
	MemoryWriteResult r = MemorySet(dir, name, rec.text, "ManagerApp", answers,
	                                MemoryNowEpoch(), &topics);
	error = r.error;
	return r.ok;
}

bool ManagerNav::DeleteMemoryRecord(const String& dir, const String& name)
{
	return !dir.IsEmpty() && MemoryDelete(dir, name);
}

bool ManagerNav::ProtectMemoryRecord(const String& dir, const String& name, int interval_secs,
                                     const Vector<MemoryQuestion>& questions, bool unprotect,
                                     const Vector<String>& answers, String& error)
{
	if(dir.IsEmpty()) {
		error = "not in a memory scope";
		return false;
	}
	MemoryRecord rec;
	if(!MemoryGet(dir, name, rec)) {
		error = "record not found: " + name;
		return false;
	}
	MemoryPolicy policy;
	if(!unprotect) {
		policy.interval_secs = interval_secs;
		for(int i = 0; i < questions.GetCount(); i++)
			policy.questions.Add(questions[i]);
		policy.protect = interval_secs > 0 || !policy.questions.IsEmpty();
	}
	MemoryWriteResult r = MemorySetPolicy(dir, name, policy, "ManagerApp", answers, MemoryNowEpoch());
	error = r.error;
	return r.ok;
}

Vector<MemoryHit> ManagerNav::SearchMemory(const String& dir, const String& query, const String& topic) const
{
	if(dir.IsEmpty())
		return Vector<MemoryHit>();
	return MemorySearch(dir, query, topic, 50);
}

MemoryReplaceResult ManagerNav::ReplaceMemoryAll(const String& dir, const String& find, const String& replace,
                                                 bool apply, const Vector<String>& answers)
{
	if(dir.IsEmpty()) {
		MemoryReplaceResult r;
		r.error = "not in a memory scope";
		return r;
	}
	return MemoryReplaceAll(dir, find, replace, "ManagerApp", apply, answers, MemoryNowEpoch());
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
