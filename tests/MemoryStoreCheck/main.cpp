// Headless checks for upsarc/Manager's memory store: schema v1 compatibility,
// the guarded write path (interval, questionnaire, penalty), unguarded delete,
// search, replace-all, policy gating, scope resolution, import and bootstrap.

#include <Manager/Manager.h>

#include <fcntl.h>
#include <unistd.h>

using namespace Upp;

static int failures = 0;
static int checks = 0;

#define EXPECT(cond) do { \
	checks++; \
	if(!(cond)) { Cerr() << "FAIL line " << __LINE__ << ": " #cond "\n"; failures++; } \
} while(0)

namespace {

String MakeTempRoot(const String& tag) {
	String dir = Format("/tmp/manager-memory-check-%s-%d", tag, MemoryNowEpoch());
	RealizeDirectory(dir);
	return dir;
}

MemoryPolicy PolicyWithQuestion(const String& q, const String& a) {
	MemoryPolicy p;
	p.protect = true;
	MemoryQuestion question;
	question.question = q;
	question.answer = a;
	p.questions.Add(question);
	return p;
}

void TestV1Compat(const String& root) {
	String dir = AppendFileName(root, "scope");
	RealizeDirectory(dir);
	String path = AppendFileName(dir, MemoryFileName("legacy"));
	SaveFile(path,"{\"name\":\"legacy\",\"text\":\"old content\"}");
	MemoryRecord rec;
	EXPECT(MemoryLoadRecord(rec, path));
	EXPECT(rec.name == "legacy");
	EXPECT(rec.text == "old content");
	EXPECT(rec.created == 0);
	EXPECT(rec.policy.interval_secs == 0);
	EXPECT(rec.policy.questions.IsEmpty());
	// A v1 record edits freely: no guard data means no barrier.
	MemoryWriteResult r = MemorySet(dir, "legacy", "updated", "test", Vector<String>(), MemoryNowEpoch());
	EXPECT(r.ok);
	EXPECT(!r.created);
}

void TestTopicsWrites(const String& root) {
	String dir = AppendFileName(root, "topics-write");
	Vector<String> topics;
	topics.Add(" ui ");
	topics.Add("");
	topics.Add("smoke");
	MemoryWriteResult r = MemorySet(dir, "topic note", "alpha beta", "tester",
	                               Vector<String>(), MemoryNowEpoch(), &topics);
	EXPECT(r.ok);
	MemoryRecord rec;
	EXPECT(MemoryGet(dir, "topic note", rec));
	EXPECT(rec.topics.GetCount() == 2);          // trimmed, empties dropped
	EXPECT(rec.topics[0] == "ui" && rec.topics[1] == "smoke");
	// A text-only write keeps the stored topics (nullptr leaves them alone).
	r = MemorySet(dir, "topic note", "alpha beta gamma", "tester", Vector<String>(),
	              MemoryNowEpoch() + 1);
	EXPECT(r.ok);
	EXPECT(MemoryGet(dir, "topic note", rec) && rec.topics.GetCount() == 2 && rec.text == "alpha beta gamma");
	// Replacement is replace-semantics: an empty list clears.
	Vector<String> none;
	r = MemorySet(dir, "topic note", "alpha beta gamma", "tester", Vector<String>(),
	              MemoryNowEpoch() + 2, &none);
	EXPECT(r.ok);
	EXPECT(MemoryGet(dir, "topic note", rec) && rec.topics.IsEmpty());
	// Topic filters see what was written.
	topics.Clear();
	topics.Add("zed");
	r = MemorySet(dir, "topic note", "beta only", "tester", Vector<String>(),
	              MemoryNowEpoch() + 3, &topics);
	EXPECT(r.ok);
	Vector<MemoryHit> hits = MemorySearch(dir, "beta", "zed", 10);
	EXPECT(hits.GetCount() == 1 && hits[0].name == "topic note");
	hits = MemorySearch(dir, "beta", "other", 10);
	EXPECT(hits.IsEmpty());
}

void TestRoundTrip(const String& root) {
	String dir = AppendFileName(root, "scope2");
	int now = MemoryNowEpoch();
	MemoryWriteResult r = MemorySet(dir, "round trip", "first text", "tester", Vector<String>(), now);
	EXPECT(r.ok);
	EXPECT(r.created);
	MemoryRecord rec;
	EXPECT(MemoryGet(dir, "round trip", rec));
	EXPECT(rec.text == "first text");
	EXPECT(rec.author == "tester");
	EXPECT(rec.created == now);
	EXPECT(rec.modified == now);
	r = MemorySet(dir, "round trip", "second text", "tester", Vector<String>(), now + 1);
	EXPECT(r.ok);
	EXPECT(!r.created);
	MemoryGet(dir, "round trip", rec);
	EXPECT(rec.text == "second text");
	EXPECT(rec.modified == now + 1);
	// Names with spaces and odd bytes round-trip through hex file names.
	EXPECT(MemorySet(dir, "odd name/\nX", "t", "tester", Vector<String>(), now).ok);
	EXPECT(MemoryGet(dir, "odd name/\nX", rec));
	EXPECT(rec.text == "t");
}

void TestIntervalGuard(const String& root) {
	String dir = AppendFileName(root, "scope3");
	int now = MemoryNowEpoch();
	EXPECT(MemorySet(dir, "gated", "v1", "tester", Vector<String>(), now).ok);
	MemoryPolicy pol;
	pol.interval_secs = 3600;
	pol.protect = true;
	EXPECT(MemorySetPolicy(dir, "gated", pol, "tester", Vector<String>(), now).ok);
	MemoryWriteResult r = MemorySet(dir, "gated", "v2", "agent", Vector<String>(), now + 60);
	EXPECT(!r.ok);
	EXPECT(r.guard.wait_secs > 0);
	EXPECT(!r.guard.penalty);
	// Simulate the interval having passed by rewinding the raw stamp.
	MemoryRecord rec;
	MemoryGet(dir, "gated", rec);
	rec.modified = now - 7200;
	MemorySaveRecord(rec, AppendFileName(dir, MemoryFileName("gated")));
	r = MemorySet(dir, "gated", "v2", "agent", Vector<String>(), now + 60);
	EXPECT(r.ok);
}

void TestQuestionnaire(const String& root) {
	String dir = AppendFileName(root, "scope4");
	int now = MemoryNowEpoch();
	EXPECT(MemorySet(dir, "qa", "v1", "tester", Vector<String>(), now).ok);
	EXPECT(MemorySetPolicy(dir, "qa", PolicyWithQuestion("Capital of Finland?", "Helsinki"),
	                      "tester", Vector<String>(), now).ok);
	Vector<String> empty;
	Vector<String> wrong;
	wrong.Add("Tampere");
	Vector<String> right;
	right.Add("helsinki"); // comparison is case-insensitive and trimmed
	// Missing answers refuse without a penalty.
	MemoryWriteResult r = MemorySet(dir, "qa", "v2", "agent", empty, now + 60);
	EXPECT(!r.ok);
	EXPECT(!r.guard.penalty);
	MemoryRecord rec;
	MemoryGet(dir, "qa", rec);
	EXPECT(rec.policy.penalty_until == 0);
	// A wrong answer refuses AND marks the penalty window, persisted on disk.
	r = MemorySet(dir, "qa", "poisoned", "agent", wrong, now + 60);
	EXPECT(!r.ok);
	EXPECT(r.guard.penalty);
	MemoryGet(dir, "qa", rec);
	EXPECT(rec.policy.penalty_until >= now + 60);
	EXPECT(rec.text == "v1"); // the poisoned edit never landed
	// Even the right answer cannot pass inside the penalty window.
	r = MemorySet(dir, "qa", "v2", "human", right, now + 61);
	EXPECT(!r.ok);
	EXPECT(r.guard.penalty);
	// After the window lapses, correct answers apply.
	MemoryGet(dir, "qa", rec);
	rec.policy.penalty_until = 0;
	MemorySaveRecord(rec, AppendFileName(dir, MemoryFileName("qa")));
	r = MemorySet(dir, "qa", "v2", "human", right, now + 400);
	EXPECT(r.ok);
	MemoryGet(dir, "qa", rec);
	EXPECT(rec.text == "v2");
}

void TestDeleteUnguarded(const String& root) {
	String dir = AppendFileName(root, "scope5");
	int now = MemoryNowEpoch();
	EXPECT(MemorySet(dir, "doomed", "v1", "tester", Vector<String>(), now).ok);
	EXPECT(MemorySetPolicy(dir, "doomed", PolicyWithQuestion("Why?", "Because"),
	                      "tester", Vector<String>(), now).ok);
	EXPECT(MemoryDelete(dir, "doomed")); // erasure stays fast for the antidote use case
	MemoryRecord rec;
	EXPECT(!MemoryGet(dir, "doomed", rec));
}

void TestPolicyIsGuarded(const String& root) {
	String dir = AppendFileName(root, "scope6");
	int now = MemoryNowEpoch();
	EXPECT(MemorySet(dir, "locked", "v1", "tester", Vector<String>(), now).ok);
	EXPECT(MemorySetPolicy(dir, "locked", PolicyWithQuestion("Say the word?", "sesame"),
	                      "tester", Vector<String>(), now).ok);
	// Lowering the protection is itself an edit: it must answer the questions.
	MemoryPolicy weak;
	weak.interval_secs = 0;
	MemoryWriteResult r = MemorySetPolicy(dir, "locked", weak, "agent", Vector<String>(), now + 60);
	EXPECT(!r.ok);
	MemoryRecord rec;
	MemoryGet(dir, "locked", rec);
	EXPECT(!rec.policy.questions.IsEmpty()); // still protected
	Vector<String> right;
	right.Add(" sesame ");
	r = MemorySetPolicy(dir, "locked", weak, "human", right, now + 60);
	EXPECT(r.ok);
	MemoryGet(dir, "locked", rec);
	EXPECT(rec.policy.questions.IsEmpty());
}

void TestSearchAndTopics(const String& root) {
	String dir = AppendFileName(root, "scope7");
	int now = MemoryNowEpoch();
	EXPECT(MemorySet(dir, "alpha", "the broker socket collision fix", "tester", Vector<String>(), now).ok);
	EXPECT(MemorySet(dir, "beta", "unrelated prose about guitars", "tester", Vector<String>(), now).ok);
	EXPECT(MemorySet(dir, "gamma", "broker takeover escalation", "tester", Vector<String>(), now).ok);
	// Tag gamma with a topic through a raw record edit.
	MemoryRecord rec;
	MemoryGet(dir, "gamma", rec);
	rec.topics.Add("broker");
	MemorySaveRecord(rec, AppendFileName(dir, MemoryFileName("gamma")));
	Vector<MemoryHit> hits = MemorySearch(dir, "broker", "", 10);
	EXPECT(hits.GetCount() == 2);
	hits = MemorySearch(dir, "broker", "broker", 10);
	EXPECT(hits.GetCount() == 1);
	EXPECT(hits.GetCount() == 1 && hits[0].name == "gamma");
	hits = MemorySearch(dir, "guitars", "broker", 10);
	EXPECT(hits.IsEmpty()); // topic filter excludes
	hits = MemorySearch(dir, "nothing here matches", "", 10);
	EXPECT(hits.IsEmpty());
}

void TestReplaceAll(const String& root) {
	String dir = AppendFileName(root, "scope8");
	int now = MemoryNowEpoch();
	EXPECT(MemorySet(dir, "one", "foo bar foo", "tester", Vector<String>(), now).ok);
	EXPECT(MemorySet(dir, "two", "no match here", "tester", Vector<String>(), now).ok);
	EXPECT(MemorySet(dir, "three", "foo again", "tester", Vector<String>(), now).ok);
	EXPECT(MemorySetPolicy(dir, "three", PolicyWithQuestion("Sure?", "yes"),
	                      "tester", Vector<String>(), now).ok);
	// Preview changes nothing.
	MemoryReplaceResult plan = MemoryReplaceAll(dir, "foo", "baz", "agent", false, Vector<String>(), now);
	EXPECT(plan.ok);
	EXPECT(plan.changes.GetCount() == 2);
	MemoryRecord rec;
	MemoryGet(dir, "one", rec);
	EXPECT(rec.text == "foo bar foo");
	// Apply stops at the first guarded refusal; earlier records stay applied.
	MemoryReplaceResult done = MemoryReplaceAll(dir, "foo", "baz", "agent", true, Vector<String>(), now);
	EXPECT(done.applied == 1);
	EXPECT(!done.error.IsEmpty());
	MemoryGet(dir, "one", rec);
	EXPECT(rec.text == "baz bar baz");
	MemoryGet(dir, "three", rec);
	EXPECT(rec.text == "foo again");
}

void TestScopeDirs() {
	String root = MakeTempRoot("scopes");
	ManagerStore store;
	store.SetRootDir(root);
	Project p;
	p.title = "proj";
	p.slug = "TestOrg/proj";
	p.org = "TestOrg";
	EXPECT(store.SaveProject(p));
	store.LoadAll();
	EXPECT(MemoryScopeDir(store, "personal") == AppendFileName(root, "user-memory"));
	EXPECT(MemoryScopeDir(store, "user") == AppendFileName(root, "user-memory"));
	EXPECT(MemoryScopeDir(store, "TestOrg/proj") == AppendFileName(AppendFileName(AppendFileName(root, "TestOrg"), "proj"), "memory"));
	EXPECT(MemoryScopeDir(store, "nowhere").IsEmpty());
}

void TestImport(const String& root) {
	String ws = AppendFileName(root, "ws");
	String notes = AppendFileName(AppendFileName(ws, ".sweagent"), "memory");
	RealizeDirectory(notes);
	SaveFile(AppendFileName(notes, "note one.md"), "imported body");
	SaveFile(AppendFileName(notes, "note-two.md"), "second body");
	String dir = AppendFileName(root, "user-memory");
	int now = MemoryNowEpoch();
	EXPECT(MemoryImportNotes(ws, dir, "importer", now) == 2);
	EXPECT(MemoryImportNotes(ws, dir, "importer", now) == 0); // idempotent
	MemoryRecord rec;
	EXPECT(MemoryGet(dir, "note one", rec));
	EXPECT(rec.text == "imported body");
	EXPECT(rec.author == "importer");
}

void TestCli(String root) {
	ManagerStore store;
	store.SetRootDir(root);
	store.LoadAll();
	String user_dir = AppendFileName(root, "user-memory");
	Vector<String> a;
	a.Add("add"); a.Add("personal"); a.Add("cli note"); a.Add("first text");
	EXPECT(CmdMemory(store, a) == 0);
	a.Clear(); a.Add("get"); a.Add("personal"); a.Add("cli note");
	EXPECT(CmdMemory(store, a) == 0);
	a.Clear(); a.Add("list"); a.Add("personal");
	EXPECT(CmdMemory(store, a) == 0);
	a.Clear(); a.Add("search"); a.Add("personal"); a.Add("first");
	EXPECT(CmdMemory(store, a) == 0);
	// Interval protection: the next set must be refused.
	a.Clear(); a.Add("protect"); a.Add("personal"); a.Add("cli note"); a.Add("3600");
	EXPECT(CmdMemory(store, a) == 0);
	a.Clear(); a.Add("set"); a.Add("personal"); a.Add("cli note"); a.Add("poisoned attempt");
	EXPECT(CmdMemory(store, a) == 1);
	MemoryRecord rec;
	EXPECT(MemoryGet(user_dir, "cli note", rec));
	EXPECT(rec.text == "first text");
	// Replace-all: preview succeeds, apply stops at the guarded refusal.
	a.Clear(); a.Add("replaceall"); a.Add("personal"); a.Add("first"); a.Add("X");
	EXPECT(CmdMemory(store, a) == 0);
	a.Add("--apply");
	EXPECT(CmdMemory(store, a) == 1);
	// Questionnaire round: asking works, unprotecting without stdin fails.
	a.Clear(); a.Add("add"); a.Add("personal"); a.Add("cli qa"); a.Add("q text");
	EXPECT(CmdMemory(store, a) == 0);
	a.Clear(); a.Add("protect"); a.Add("personal"); a.Add("cli qa"); a.Add("ask"); a.Add("Why?"); a.Add("Because");
	EXPECT(CmdMemory(store, a) == 0);
	a.Clear(); a.Add("unprotect"); a.Add("personal"); a.Add("cli qa");
	EXPECT(CmdMemory(store, a) == 1); // stdin is /dev/null: EOF refuses
	// Delete stays free even while protected.
	a.Clear(); a.Add("delete"); a.Add("personal"); a.Add("cli note");
	EXPECT(CmdMemory(store, a) == 0);
	// Import from a fake workspace.
	String ws = AppendFileName(root, "importws");
	RealizeDirectory(AppendFileName(AppendFileName(ws, ".sweagent"), "memory"));
	SaveFile(AppendFileName(AppendFileName(AppendFileName(ws, ".sweagent"), "memory"), "imp.md"), "body");
	a.Clear(); a.Add("import"); a.Add(ws);
	EXPECT(CmdMemory(store, a) == 0);
	MemoryRecord imp;
	EXPECT(MemoryGet(user_dir, "imp", imp));
	EXPECT(imp.text == "body");
	// Unknown targets are refused everywhere.
	a.Clear(); a.Add("list"); a.Add("nosuchorg/nosuchrepo");
	EXPECT(CmdMemory(store, a) == 1);
	// The topics action replaces the list of an existing record and refuses unknown ones.
	a.Clear(); a.Add("topics"); a.Add("personal"); a.Add("imp"); a.Add("alpha, beta");
	EXPECT(CmdMemory(store, a) == 0);
	MemoryRecord topical;
	EXPECT(MemoryGet(user_dir, "imp", topical));
	EXPECT(topical.topics.GetCount() == 2 && topical.topics[0] == "alpha" && topical.topics[1] == "beta");
	a.Clear(); a.Add("topics"); a.Add("personal"); a.Add("ghost"); a.Add("x");
	EXPECT(CmdMemory(store, a) == 1);
	// Clearing with no list at all empties the topics.
	a.Clear(); a.Add("topics"); a.Add("personal"); a.Add("imp");
	EXPECT(CmdMemory(store, a) == 0);
	EXPECT(MemoryGet(user_dir, "imp", topical) && topical.topics.IsEmpty());
}

void TestBootstrap(const String& root) {
	String fresh = AppendFileName(root, "fresh-root");
	String error;
	EXPECT(EnsurePlansRoot(fresh, error));
	EXPECT(DirectoryExists(AppendFileName(fresh, ".git")));
	EXPECT(FileExists(AppendFileName(fresh, "README.md")));
	EXPECT(EnsurePlansRoot(fresh, error)); // idempotent
}

void TestConfigOverride(const String& root) {
	String cfg_dir = AppendFileName(root, "cfg-override");
	RealizeDirectory(cfg_dir);
	String sandbox_root = AppendFileName(cfg_dir, "plans-root");
	String cfg_path = AppendFileName(cfg_dir, "config.json");
	SaveFile(cfg_path, Format("{\"root\":\"%s\",\"scan_roots\":[{\"dir\":\"%s\",\"org\":\"Sandbox\"}]}",
	                          sandbox_root, cfg_dir));
	SetEnv("MANAGER_CONFIG_PATH", cfg_path);
	EXPECT(ManagerConfigPath() == cfg_path);
	String r;
	bool has = false;
	EXPECT(ManagerLoadRoot(r, has));
	EXPECT(has && r == NormalizePath(sandbox_root));
	Vector<ManagerScanRoot> roots;
	EXPECT(ManagerLoadScanRoots(roots));
	EXPECT(roots.GetCount() == 1 && roots[0].org == "Sandbox" &&
	       roots[0].dir == NormalizePath(cfg_dir));
	// The override is authoritative: an existing-but-empty override file must not
	// fall back to the home configuration.
	SaveFile(cfg_path, "{}");
	r.Clear();
	has = true;
	EXPECT(ManagerLoadRoot(r, has));
	EXPECT(!has);
	// Clearing the env restores the normal lookup path.
	SetEnv("MANAGER_CONFIG_PATH", "");
	r.Clear();
	has = true;
	EXPECT(ManagerLoadRoot(r, has));
}

}

int main(int argv, char* argc[]) {
	// Null stdin: questionnaire prompts must hit EOF deterministically in tests.
	int devnull = open("/dev/null", O_RDONLY);
	if(devnull >= 0) {
		dup2(devnull, 0);
		close(devnull);
	}
	String root = MakeTempRoot("main");
	TestV1Compat(root);
	TestRoundTrip(root);
	TestIntervalGuard(root);
	TestQuestionnaire(root);
	TestDeleteUnguarded(root);
	TestPolicyIsGuarded(root);
	TestSearchAndTopics(root);
	TestTopicsWrites(root);
	TestReplaceAll(root);
	TestScopeDirs();
	TestImport(root);
	TestCli(root);
	TestBootstrap(root);
	TestConfigOverride(root);
	Cout() << checks << " checks, " << failures << " failures\n";
	return failures == 0 ? 0 : 1;
}