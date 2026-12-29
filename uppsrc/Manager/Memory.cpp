#include "Manager.h"

#include <stdio.h>
#include <time.h>

NAMESPACE_UPP

namespace {

const int kMemoryDefaultPenaltySecs = 300;

int Imax(int a, int b) { return a > b ? a : b; }

// Field-by-field clone: the staged Vector is move-only, so policies are never
// copied wholesale.
MemoryPolicy ClonePolicy(const MemoryPolicy& src) {
	MemoryPolicy dst;
	dst.interval_secs = src.interval_secs;
	dst.penalty_until = src.penalty_until;
	dst.protect = src.protect;
	for(int i = 0; i < src.questions.GetCount(); i++)
		dst.questions.Add(src.questions[i]);
	return dst;
}

// Encode every byte so names are reversible and never become path components.
String EncodeName(const String& name) {
	static const char hex[] = "0123456789abcdef";
	String out;
	for(int i = 0; i < name.GetCount(); i++) {
		byte c = (byte)name[i];
		out.Cat(hex[c >> 4]);
		out.Cat(hex[c & 15]);
	}
	return out;
}

int CountOccurrences(const String& hay, const String& needle) {
	if(needle.IsEmpty())
		return 0;
	int count = 0, pos = 0;
	while((pos = hay.Find(needle, pos)) >= 0) {
		count++;
		pos += needle.GetCount();
	}
	return count;
}

String ReplaceAllText(const String& text, const String& find, const String& replace) {
	if(find.IsEmpty())
		return text;
	String out;
	int pos = 0, at;
	while((at = text.Find(find, pos)) >= 0) {
		out.Cat(text.Mid(pos, at - pos));
		out.Cat(replace);
		pos = at + find.GetCount();
	}
	out.Cat(text.Mid(pos));
	return out;
}

bool AnswerMatches(const String& given, const String& expected) {
	return ToLower(TrimBoth(given)) == ToLower(TrimBoth(expected));
}

// Reads one answer line per question from stdin. Returns false when stdin ends
// before every question was answered; an empty answer counts as answered-wrong.
bool PromptAnswers(const MemoryRecord& rec, Vector<String>& answers) {
	answers.Clear();
	for(int i = 0; i < rec.policy.questions.GetCount(); i++) {
		fprintf(stdout, "Q%d: %s\n> ", i + 1, (const char *)rec.policy.questions[i].question);
		fflush(stdout);
		char buf[4096];
		if(!fgets(buf, sizeof(buf), stdin))
			return false;
		answers.Add(TrimBoth(String(buf)));
	}
	return true;
}

Vector<String> ListRecordPaths(const String& dir) {
	Vector<String> paths;
	if(!DirectoryExists(dir))
		return paths;
	FindFile ff(AppendFileName(dir, "*.json"));
	while(ff) {
		if(ff.IsFile())
			paths.Add(ff.GetPath());
		ff.Next();
	}
	Sort(paths);
	return paths;
}

String RefusalText(const MemoryGuard& g) {
	if(g.penalty)
		return Format("refused: penalty window after a wrong answer, %d s left", g.wait_secs);
	return Format("refused: minimum edit interval active, %d s left", g.wait_secs);
}

}

void MemoryPolicy::Jsonize(JsonIO& json) {
	json("interval", interval_secs)("questions", questions)
	    ("penalty_until", penalty_until)("protected", protect);
}

void MemoryRecord::Jsonize(JsonIO& json) {
	json("name", name)("text", text)("author", author)("created", created)
	    ("modified", modified)("topics", topics)("policy", policy);
}

int MemoryNowEpoch() {
	return (int)time(0);
}

MemoryGuard EvaluateMemoryEdit(MemoryRecord& rec, const Vector<String>& answers, int now) {
	MemoryGuard g;
	const MemoryPolicy& p = rec.policy;
	if(p.penalty_until > now) {
		g.ok = false;
		g.penalty = true;
		g.wait_secs = p.penalty_until - now;
		return g;
	}
	if(p.interval_secs > 0 && rec.modified > 0) {
		int elapsed = now - rec.modified;
		if(elapsed < p.interval_secs) {
			g.ok = false;
			g.wait_secs = p.interval_secs - elapsed;
			return g;
		}
	}
	if(!p.questions.IsEmpty()) {
		for(int i = 0; i < p.questions.GetCount() && i < answers.GetCount(); i++) {
			if(!AnswerMatches(answers[i], p.questions[i].answer)) {
				// A supplied-but-wrong answer marks a penalty window; simply
				// missing answers only refuse this attempt.
				g.ok = false;
				g.penalty = true;
				int span = Imax(p.interval_secs, kMemoryDefaultPenaltySecs);
				rec.policy.penalty_until = Imax(rec.policy.penalty_until, now + span);
				g.wait_secs = rec.policy.penalty_until - now;
				return g;
			}
		}
		if(answers.GetCount() < p.questions.GetCount()) {
			g.ok = false;
			return g;
		}
	}
	return g;
}

String MemoryFileName(const String& name) {
	return EncodeName(name) + ".json";
}

String MemoryScopeDir(ManagerStore& store, const String& target) {
	if(target == "personal" || target == "user")
		return AppendFileName(store.RootDir(), "user-memory");
	String slug = store.ResolveProjectSlug(target);
	if(slug.IsEmpty())
		return String();
	// Route through the store's own org -> root mapping so project memory
	// lives beside wherever that project is actually stored.
	return AppendFileName(store.ProjectDir(slug), "memory");
}

bool MemoryLoadRecord(MemoryRecord& rec, const String& path) {
	return LoadFromJson(rec, LoadFile(path));
}

bool MemorySaveRecord(const MemoryRecord& rec, const String& path) {
	return StoreAsJsonFile(rec, path, true);
}

Vector<MemoryRecord> MemoryListScope(const String& dir) {
	Vector<MemoryRecord> records;
	Vector<String> paths = ListRecordPaths(dir);
	for(int i = 0; i < paths.GetCount(); i++) {
		MemoryRecord rec;
		if(MemoryLoadRecord(rec, paths[i]) && !rec.name.IsEmpty())
			records.Add(pick(rec));
	}
	Sort(records, [](const MemoryRecord& a, const MemoryRecord& b){ return a.name < b.name; });
	return records;
}

bool MemoryGet(const String& dir, const String& name, MemoryRecord& out) {
	String path = AppendFileName(dir, MemoryFileName(name));
	if(!FileExists(path))
		return false;
	return MemoryLoadRecord(out, path);
}

MemoryWriteResult MemorySet(const String& dir, const String& name, const String& text,
                            const String& author, const Vector<String>& answers, int now,
                            const Vector<String>* topics) {
	MemoryWriteResult r;
	if(name.IsEmpty()) {
		r.error = "empty record name";
		return r;
	}
	String path = AppendFileName(dir, MemoryFileName(name));
	bool exists = FileExists(path);
	MemoryRecord rec;
	if(exists) {
		if(!MemoryLoadRecord(rec, path)) {
			r.error = Format("cannot read existing record: %s", path);
			return r;
		}
		MemoryGuard g = EvaluateMemoryEdit(rec, answers, now);
		if(!g.ok) {
			r.guard = g;
			r.error = RefusalText(g);
			if(g.penalty && !MemorySaveRecord(rec, path))
				r.error += " (warning: penalty could not be persisted)";
			return r;
		}
	}
	if(!DirectoryExists(dir) && !RealizeDirectory(dir)) {
		r.error = Format("cannot create %s", dir);
		return r;
	}
	if(!exists) {
		rec.name = name;
		rec.created = now;
		r.created = true;
	}
	rec.text = text;
	rec.modified = now;
	rec.author = author;
	if(topics) {
		// Replace semantics: trimmed entries only, empties dropped.
		Vector<String> clean;
		for(int i = 0; i < topics->GetCount(); i++) {
			String t = TrimBoth((*topics)[i]);
			if(!t.IsEmpty())
				clean.Add(t);
		}
		rec.topics.Clear();
		for(int i = 0; i < clean.GetCount(); i++)
			rec.topics.Add(clean[i]);
	}
	if(!MemorySaveRecord(rec, path)) {
		r.error = Format("cannot write %s", path);
		return r;
	}
	r.ok = true;
	return r;
}

bool MemoryDelete(const String& dir, const String& name) {
	return FileDelete(AppendFileName(dir, MemoryFileName(name)));
}

MemoryWriteResult MemorySetPolicy(const String& dir, const String& name, const MemoryPolicy& policy,
                                  const String& author, const Vector<String>& answers, int now) {
	// (const MemoryPolicy& keeps every caller copy-free; the staged Vector has
	// move-only transfers, so policies are assembled field by field.)
	MemoryWriteResult r;
	String path = AppendFileName(dir, MemoryFileName(name));
	if(!FileExists(path)) {
		r.error = Format("no record to change: %s", name);
		return r;
	}
	MemoryRecord rec;
	if(!MemoryLoadRecord(rec, path)) {
		r.error = Format("cannot read existing record: %s", path);
		return r;
	}
	// Changing protection is itself a guarded edit: the barred agent cannot
	// lower the barrier it is behind.
	MemoryGuard g = EvaluateMemoryEdit(rec, answers, now);
	if(!g.ok) {
		r.guard = g;
		r.error = RefusalText(g);
		if(g.penalty && !MemorySaveRecord(rec, path))
			r.error += " (warning: penalty could not be persisted)";
		return r;
	}
	rec.policy.interval_secs = policy.interval_secs;
	rec.policy.questions.Clear();
	for(const MemoryQuestion& q : policy.questions)
		rec.policy.questions.Add(q);
	rec.policy.protect = policy.protect;
	rec.policy.penalty_until = Imax(rec.policy.penalty_until, policy.penalty_until);
	rec.modified = now;
	rec.author = author;
	if(!MemorySaveRecord(rec, path)) {
		r.error = Format("cannot write %s", path);
		return r;
	}
	r.ok = true;
	return r;
}

Vector<MemoryHit> MemorySearch(const String& dir, const String& query, const String& topic,
                               int max_hits) {
	Vector<MemoryHit> hits;
	String q = TrimBoth(query);
	if(q.IsEmpty())
		return hits;
	Vector<String> terms;
	for(const String& t : Split(q, ' ', true)) {
		String low = ToLower(TrimBoth(t));
		if(!low.IsEmpty())
			terms.Add(low);
	}
	if(terms.IsEmpty())
		return hits;
	String topic_low = ToLower(TrimBoth(topic));
	for(const MemoryRecord& rec : MemoryListScope(dir)) {
		if(!topic_low.IsEmpty()) {
			bool has = false;
			for(const String& t : rec.topics) {
				if(ToLower(TrimBoth(t)) == topic_low) {
					has = true;
					break;
				}
			}
			if(!has)
				continue;
		}
		String name_low = ToLower(rec.name);
		String text_low = ToLower(rec.text);
		int score = 0;
		for(const String& t : terms) {
			score += CountOccurrences(text_low, t);
			if(name_low.Find(t) >= 0)
				score += 5;
		}
		if(score <= 0)
			continue;
		MemoryHit& hit = hits.Add();
		hit.name = rec.name;
		hit.score = score;
		for(const String& line : Split(rec.text, '\n')) {
			if(hit.snippets.GetCount() >= 5)
				break;
			String low_line = ToLower(line);
			for(const String& t : terms) {
				if(low_line.Find(t) >= 0) {
					String snippet = TrimBoth(line);
					if(snippet.GetCount() > 200)
						snippet = snippet.Mid(0, 200) + "...";
					hit.snippets.Add(snippet);
					break;
				}
			}
		}
	}
	Sort(hits, [](const MemoryHit& a, const MemoryHit& b){ return a.score > b.score; });
	if(max_hits <= 0)
		max_hits = 10;
	if(hits.GetCount() > max_hits)
		hits.SetCount(max_hits);
	return hits;
}

MemoryReplaceResult MemoryReplaceAll(const String& dir, const String& find, const String& replace,
                                     const String& author, bool apply,
                                     const Vector<String>& answers, int now) {
	MemoryReplaceResult r;
	if(find.IsEmpty()) {
		r.error = "empty search text";
		return r;
	}
	for(const MemoryRecord& rec : MemoryListScope(dir)) {
		int n = CountOccurrences(rec.text, find);
		if(n <= 0)
			continue;
		r.changes.Add(Format("%s: %d replacement(s)", rec.name, n));
		if(!apply) {
			r.ok = true;
			continue;
		}
		MemoryWriteResult w = MemorySet(dir, rec.name, ReplaceAllText(rec.text, find, replace),
		                              author, answers, now);
		if(!w.ok) {
			r.error = Format("%d record(s) applied, stopped at '%s': %s",
			                 r.applied, rec.name, w.error);
			return r;
		}
		r.applied++;
	}
	r.ok = true;
	return r;
}

int MemoryImportNotes(const String& source_ws, const String& dir, const String& author, int now) {
	String src = AppendFileName(AppendFileName(source_ws, ".sweagent"), "memory");
	if(!DirectoryExists(src))
		return 0;
	int imported = 0;
	FindFile ff(AppendFileName(src, "*.md"));
	while(ff) {
		if(ff.IsFile() && ff.GetName().EndsWith(".md")) {
			String title = ff.GetName().Left(ff.GetName().GetCount() - 3);
			MemoryRecord existing;
			if(!MemoryGet(dir, title, existing)) {
				String content = LoadFile(ff.GetPath());
				if(!content.IsVoid() &&
				   MemorySet(dir, title, content, author, Vector<String>(), now).ok)
					imported++;
			}
		}
		ff.Next();
	}
	return imported;
}

bool EnsurePlansRoot(const String& dir, String& error) {
	if(DirectoryExists(AppendFileName(dir, ".git")))
		return true;
	if(!RealizeDirectory(dir)) {
		error = Format("cannot create %s", dir);
		return false;
	}
	String readme = AppendFileName(dir, "README.md");
	if(!FileExists(readme))
		SaveFile(readme, "# Plans\n\nPlans contains project plans managed with the Manager tool.\n");
	String agents = AppendFileName(dir, "AGENTS.md");
	if(!FileExists(agents))
		SaveFile(agents, "# Instructions for agents working with Plans\n\nRead README.md for the data layout and command examples.\n");
	String quoted = dir;
	quoted.Replace("\"", "\\\"");
	String out;
	int rc = Sys(Format("git -C \"%s\" init", quoted), out);
	if(rc != 0) {
		error = Format("git init failed (rc %d): %s", rc, TrimBoth(out));
		return false;
	}
	return true;
}

namespace {

// Shared target resolution for every subcommand.
bool ResolveTarget(ManagerStore& store, const Vector<String>& args, int at, String& dir, String& what) {
	if(args.GetCount() <= at) {
		what = "missing target";
		return false;
	}
	dir = MemoryScopeDir(store, args[at]);
	if(dir.IsEmpty()) {
		what = Format("project not found: %s", args[at]);
		return false;
	}
	return true;
}

int CmdMemorySearch(ManagerStore& store, const Vector<String>& args) {
	String dir, what;
	if(!ResolveTarget(store, args, 1, dir, what) || args.GetCount() < 3 || TrimBoth(args[2]).IsEmpty()) {
		Cerr() << "Manager: memory search needs <target> <query>: " << what << "\n";
		return 1;
	}
	String topic;
	for(int i = 3; i < args.GetCount(); i++) {
		if(args[i] == "--topic" && i + 1 < args.GetCount()) {
			topic = args[++i];
		}
	}
	Vector<MemoryHit> hits = MemorySearch(dir, args[2], topic, 20);
	if(hits.IsEmpty()) {
		Cout() << "No memory matches.\n";
		return 0;
	}
	for(const MemoryHit& hit : hits) {
		Cout() << hit.name << "  (score " << hit.score << ")\n";
		for(const String& snippet : hit.snippets)
			Cout() << "    " << snippet << "\n";
	}
	return 0;
}

int CmdMemoryProtect(ManagerStore& store, const Vector<String>& args) {
	// protect <target> <name> <interval-secs>
	// protect <target> <name> ask "<question>" "<answer>"
	// protect <target> <name> unask <1-based index>
	String dir, what;
	if(!ResolveTarget(store, args, 1, dir, what) || args.GetCount() < 4 || args[2].IsEmpty()) {
		Cerr() << "Manager: memory protect needs <target> <name> <kind ...>: " << what << "\n";
		return 1;
	}
	String name = args[2];
	MemoryRecord rec;
	if(!MemoryGet(dir, name, rec)) {
		Cerr() << "Manager: memory not found: " << name << "\n";
		return 1;
	}
	MemoryPolicy policy = ClonePolicy(rec.policy);
	if(args.GetCount() >= 5 && args[3] == "ask") {
		if(args.GetCount() < 6) {
			Cerr() << "Manager: protect ask needs <question> <answer>\n";
			return 1;
		}
		MemoryQuestion q;
		q.question = args[4];
		q.answer = args[5];
		policy.questions.Add(q);
		policy.protect = true;
	}
	else if(args.GetCount() >= 5 && args[3] == "unask") {
		int idx = ScanInt(args[4]) - 1;
		if(idx < 0 || idx >= policy.questions.GetCount()) {
			Cerr() << "Manager: no such question index\n";
			return 1;
		}
		policy.questions.Remove(idx);
	}
	else if(args.GetCount() == 4) {
		const String& v = args[3];
		bool digits = !v.IsEmpty();
		for(int i = 0; i < v.GetCount(); i++)
			if(v[i] < '0' || v[i] > '9')
				digits = false;
		if(!digits) {
			Cerr() << "Manager: interval must be a non-negative integer\n";
			return 1;
		}
		policy.interval_secs = ScanInt(v);
		policy.protect = policy.interval_secs > 0 || !policy.questions.IsEmpty();
	}
	else {
		Cerr() << "Manager: protect kinds: <interval-secs>, ask <q> <a>, unask <i>\n";
		return 1;
	}
	// The existing questions still gate this very change.
	MemoryRecord current;
	Vector<String> answers;
	if(!rec.policy.questions.IsEmpty()) {
		if(!PromptAnswers(rec, answers)) {
			Cerr() << "Manager: questionnaire needs one answer line per question on stdin\n";
			return 1;
		}
	}
	MemoryWriteResult r = MemorySetPolicy(dir, name, policy, "mgr", answers, MemoryNowEpoch());
	if(!r.ok) {
		Cerr() << "Manager: " << r.error << "\n";
		return 1;
	}
	Cout() << "Protected " << name << ": interval " << policy.interval_secs << " s, "
	       << policy.questions.GetCount() << " question(s)\n";
	return 0;
}

int CmdMemoryUnprotect(ManagerStore& store, const Vector<String>& args) {
	String dir, what;
	if(!ResolveTarget(store, args, 1, dir, what) || args.GetCount() < 3 || args[2].IsEmpty()) {
		Cerr() << "Manager: memory unprotect needs <target> <name>: " << what << "\n";
		return 1;
	}
	MemoryRecord rec;
	if(!MemoryGet(dir, args[2], rec)) {
		Cerr() << "Manager: memory not found: " << args[2] << "\n";
		return 1;
	}
	Vector<String> answers;
	if(!rec.policy.questions.IsEmpty() && !PromptAnswers(rec, answers)) {
		Cerr() << "Manager: questionnaire needs one answer line per question on stdin\n";
		return 1;
	}
	MemoryPolicy policy; // all defaults: no interval, no questions, not protected
	MemoryWriteResult r = MemorySetPolicy(dir, args[2], policy, "mgr", answers, MemoryNowEpoch());
	if(!r.ok) {
		Cerr() << "Manager: " << r.error << "\n";
		return 1;
	}
	Cout() << "Unprotected " << args[2] << "\n";
	return 0;
}

int CmdMemoryReplaceAll(ManagerStore& store, const Vector<String>& args) {
	String dir, what;
	if(!ResolveTarget(store, args, 1, dir, what) || args.GetCount() < 4) {
		Cerr() << "Manager: memory replaceall needs <target> <find> <replace> [--apply]: " << what << "\n";
		return 1;
	}
	bool apply = false;
	String find = args[2], replace = args[3];
	for(int i = 4; i < args.GetCount(); i++) {
		if(args[i] == "--apply")
			apply = true;
	}
	MemoryReplaceResult r = MemoryReplaceAll(dir, find, replace, "mgr", apply, Vector<String>(),
	                                        MemoryNowEpoch());
	if(!r.ok) {
		Cerr() << "Manager: " << r.error << "\n";
		return 1;
	}
	if(r.changes.IsEmpty()) {
		Cout() << "Nothing to replace.\n";
		return 0;
	}
	if(!apply) {
		Cout() << "Planned changes (" << r.changes.GetCount() << " record(s), pass --apply to run):\n";
		for(const String& line : r.changes)
			Cout() << "  " << line << "\n";
		return 0;
	}
	Cout() << "Applied " << r.applied << " of " << r.changes.GetCount() << " record(s).\n";
	if(!r.error.IsEmpty())
		Cerr() << "Manager: " << r.error << "\n";
	return r.error.IsEmpty() ? 0 : 1;
}

int CmdMemoryImport(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 2) {
		Cerr() << "Manager: memory import needs <workspace-dir> [target]\n";
		return 1;
	}
	String target = args.GetCount() > 2 ? args[2] : String("personal");
	String dir = MemoryScopeDir(store, target);
	if(dir.IsEmpty()) {
		Cerr() << "Manager: target not found: " << target << "\n";
		return 1;
	}
	if(!DirectoryExists(args[1])) {
		Cerr() << "Manager: workspace not found: " << args[1] << "\n";
		return 1;
	}
	int imported = MemoryImportNotes(args[1], dir, "mgr-import", MemoryNowEpoch());
	Cout() << "Imported " << imported << " note(s) into " << target << "\n";
	return 0;
}

// Replace a record's topic list; the text stays as it is, so only the metadata
// changes -- the write still goes through the guard like every other mutation.
int CmdMemoryTopics(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 3 || args[2].IsEmpty()) {
		Cerr() << "Manager: memory topics needs <target> <name>\n";
		return 1;
	}
	String dir, what;
	if(!ResolveTarget(store, args, 1, dir, what)) {
		Cerr() << "Manager: " << what << "\n";
		return 1;
	}
	String name = args[2];
	String path = AppendFileName(dir, MemoryFileName(name));
	MemoryRecord rec;
	if(!FileExists(path) || !MemoryLoadRecord(rec, path) || rec.name != name) {
		Cerr() << "Manager: memory not found: " << name << "\n";
		return 1;
	}
	// Without a topic list this is a pure listing -- reading must never touch
	// the record (the old empty-list fallthrough cleared stored topics via
	// MemorySet's replace semantics) and must not demand questionnaire stdin.
	if(args.GetCount() <= 3) {
		if(rec.topics.GetCount() == 0) {
			Cout() << Format("'%s' has no topics\n", name);
			return 0;
		}
		Cout() << Format("'%s' topics:\n", name);
		for(const String& t : rec.topics)
			Cout() << "  " << t << "\n";
		return 0;
	}
	Vector<String> topics;
	{
		int start = 0;
		for(int i = 0; i <= args[3].GetCount(); i++) {
			if(i < args[3].GetCount() && args[3][i] != ',')
				continue;
			String t = TrimBoth(args[3].Mid(start, i - start));
			if(!t.IsEmpty())
				topics.Add(t);
			start = i + 1;
		}
	}
	Vector<String> answers;
	if(!rec.policy.questions.IsEmpty() && !PromptAnswers(rec, answers)) {
		Cerr() << "Manager: questionnaire needs one answer line per question on stdin\n";
		return 1;
	}
	MemoryWriteResult r = MemorySet(dir, name, rec.text, "mgr", answers, MemoryNowEpoch(), &topics);
	if(!r.ok) {
		Cerr() << "Manager: " << r.error << "\n";
		return 1;
	}
	Cout() << Format("Topics set on '%s': %s\n", name, topics.GetCount() ? Join(topics, ", ") : String("(none)"));
	return 0;
}

}

int CmdMemory(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 2) {
		Cerr() << "usage: Manager memory {add|set|get|delete|list} <target> <name> [text]\n"
		       << "       Manager memory search <target> <query> [--topic <topic>]\n"
		       << "       Manager memory protect <target> <name> <interval-secs|ask <q> <a>|unask <i>>\n"
		       << "       Manager memory unprotect <target> <name>\n"
		       << "       Manager memory replaceall <target> <find> <replace> [--apply]\n"
		       << "       Manager memory import <workspace-dir> [target]\n"
		       << "       Manager memory topics <target> <name> [comma,separated,topics]\n"
		       << "target is <org/repo> or 'personal' for the root-level personal memory\n"
		       << "protected records refuse edits inside their interval and ask their\n"
		       << "questionnaire on stdin (answers must all be correct); delete stays free\n";
		return 1;
	}
	String action = args[0];
	if(action == "search")
		return CmdMemorySearch(store, args);
	if(action == "protect")
		return CmdMemoryProtect(store, args);
	if(action == "unprotect")
		return CmdMemoryUnprotect(store, args);
	if(action == "replaceall")
		return CmdMemoryReplaceAll(store, args);
	if(action == "import")
		return CmdMemoryImport(store, args);
	if(action == "topics")
		return CmdMemoryTopics(store, args);

	String dir, what;
	if(!ResolveTarget(store, args, 1, dir, what)) {
		Cerr() << "Manager: " << what << "\n";
		return 1;
	}
	if(action == "list" && args.GetCount() == 2) {
		for(const MemoryRecord& rec : MemoryListScope(dir))
			Cout() << rec.name << (rec.policy.protect ? " [protected]" : "") << "\n";
		return 0;
	}
	bool write = action == "add" || action == "set";
	if((!write && action != "get" && action != "delete") ||
	   args.GetCount() != (write ? 4 : 3) || args[2].IsEmpty()) {
		Cerr() << "Manager: invalid memory command; see Manager --help\n";
		return 1;
	}
	String name = args[2];
	String path = AppendFileName(dir, MemoryFileName(name));
	bool exists = FileExists(path);
	if(action == "add" && exists) {
		Cerr() << "Manager: memory already exists: " << name << "\n";
		return 1;
	}
	if(action != "add" && !exists) {
		Cerr() << "Manager: memory not found: " << name << "\n";
		return 1;
	}
	if(action == "delete") {
		if(!MemoryDelete(dir, name)) { Cerr() << "Manager: cannot delete " << path << "\n"; return 1; }
		return 0;
	}
	if(action == "get") {
		MemoryRecord rec;
		if(!MemoryLoadRecord(rec, path) || rec.name != name) {
			Cerr() << "Manager: invalid memory: " << path << "\n";
			return 1;
		}
		Cout() << rec.text;
		return 0;
	}
	// add / set go through the guarded write path. A protected record asks its
	// questionnaire on stdin before the edit is allowed.
	MemoryRecord current;
	Vector<String> answers;
	if(exists && MemoryLoadRecord(current, path) && !current.policy.questions.IsEmpty()) {
		if(!PromptAnswers(current, answers)) {
			Cerr() << "Manager: questionnaire needs one answer line per question on stdin\n";
			return 1;
		}
	}
	MemoryWriteResult r = MemorySet(dir, name, args[3], "mgr", answers, MemoryNowEpoch());
	if(!r.ok) {
		Cerr() << "Manager: " << r.error << "\n";
		return 1;
	}
	return 0;
}

END_UPP_NAMESPACE