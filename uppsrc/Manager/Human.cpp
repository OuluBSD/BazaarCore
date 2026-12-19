#include "Manager.h"

NAMESPACE_UPP

// Record format (one file per record: <root>/human-input/H0001.json):
//   {
//     "id":      "H0001",
//     "created": "2026-12-19 09:30:12",
//     "text":    "<the human message, byte-for-byte>",
//     "links":   [ {"kind":"project","ref":"OuluBSD/BazaarCore"},
//                  {"kind":"phase","ref":"OuluBSD/BazaarCore#3"},
//                  {"kind":"task","ref":"OuluBSD/BazaarCore#12"} ]
//   }
// Links are validated against the store when they are written. "repo" is accepted
// as an alias for "project", because a repository is a project in this model.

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

namespace {

String HumanDir(const ManagerStore& store) {
	return AppendFileName(store.RootDir(), "human-input");
}

String HumanPath(const ManagerStore& store, const String& id) {
	return AppendFileName(HumanDir(store), id + ".json");
}

// Lists record ids sorted; ok is false if a record cannot be read.
Vector<String> HumanIds(const ManagerStore& store, bool& ok) {
	Vector<String> ids;
	ok = true;
	FindFile ff(AppendFileName(HumanDir(store), "H*.json"));
	while(ff) {
		if(ff.IsFile())
			ids.Add(GetFileTitle(ff.GetName()));
		ff.Next();
	}
	Sort(ids);
	return ids;
}

bool LoadHuman(const ManagerStore& store, const String& id, ManagerHumanRecord& r) {
	String path = HumanPath(store, id);
	if(!FileExists(path) || !LoadFromJson(r, LoadFile(path)) || r.id != id) {
		Cerr() << "Manager: invalid human-input record: " << path << "\n";
		return false;
	}
	return true;
}

int NextHumanNumber(const ManagerStore& store) {
	bool ok;
	int max_n = 0;
	for(const String& id : HumanIds(store, ok))
		max_n = max(max_n, StrInt(~id + 1));
	return max_n + 1;
}

// Accepts "project:ref", "repo:ref", "phase:org/repo#seq", "task:org/repo#seq".
bool ParseLink(const ManagerStore& store, const String& spec, ManagerHumanLink& out) {
	int colon = spec.Find(':');
	if(colon <= 0) {
		Cerr() << "Manager: link must be kind:ref (project, phase, task): " << spec << "\n";
		return false;
	}
	String kind = ToLower(spec.Left(colon));
	String ref = spec.Mid(colon + 1);
	if(kind == "repo") kind = "project";
	if(kind == "project") {
		String slug = store.ResolveProjectSlug(ref);
		if(slug.IsEmpty()) {
			Cerr() << "Manager: project not found: " << ref << "\n";
			return false;
		}
		out.kind = "project";
		out.ref = slug;
		return true;
	}
	if(kind != "phase" && kind != "task") {
		Cerr() << "Manager: unknown link kind: " << kind << " (project, phase, task)\n";
		return false;
	}
	int hash = ref.Find('#');
	if(hash <= 0 || hash + 1 >= ref.GetCount()) {
		Cerr() << "Manager: " << kind << " link must be org/repo#seq: " << spec << "\n";
		return false;
	}
	String slug = store.ResolveProjectSlug(ref.Left(hash));
	if(slug.IsEmpty()) {
		Cerr() << "Manager: project not found: " << ref.Left(hash) << "\n";
		return false;
	}
	String seq_text = ref.Mid(hash + 1);
	int seq = StrInt(seq_text);
	if(seq <= 0 || AsString(seq) != seq_text) {
		Cerr() << "Manager: sequence must be a positive number: " << spec << "\n";
		return false;
	}
	bool found = kind == "phase" ? store.FindPhase(slug, seq) != NULL
	                             : store.FindTask(slug, seq) != NULL;
	if(!found) {
		Cerr() << "Manager: " << kind << " not found: " << slug << "#" << seq << "\n";
		return false;
	}
	out.kind = kind;
	out.ref = slug + "#" + AsString(seq);
	return true;
}

// Reads all of stdin, including newlines and bytes after the first line.
String ReadAllStdin() {
	String out;
	char buf[4096];
	size_t n;
	while((n = fread(buf, 1, sizeof(buf), stdin)) > 0)
		out.Cat(buf, (int)n);
	return out;
}

String Stamp() {
	Time t = GetSysTime();
	return Format("%04d-%02d-%02d %02d:%02d:%02d", t.year, t.month, t.day, t.hour, t.minute, t.second);
}

int Usage() {
	Cerr() << "usage: Manager human add  <text|-> [kind:ref ...]\n"
	       << "       Manager human list\n"
	       << "       Manager human show <id>\n"
	       << "       Manager human link <id> kind:ref [kind:ref ...]\n";
	return 1;
}

}

int CmdHuman(ManagerStore& store, const Vector<String>& args) {
	if(args.IsEmpty()) return Usage();
	String action = args[0];

	if(action == "list" && args.GetCount() == 1) {
		bool ok;
		for(const String& id : HumanIds(store, ok)) {
			ManagerHumanRecord r;
			if(!LoadHuman(store, id, r)) return 1;
			String first = r.text.Left(r.text.Find('\n') < 0 ? r.text.GetCount() : r.text.Find('\n'));
			Cout() << r.id << "  " << r.created << "  links=" << r.links.GetCount()
			       << "  " << first.Left(70) << "\n";
		}
		return 0;
	}

	if(action == "show" && args.GetCount() == 2) {
		ManagerHumanRecord r;
		if(!LoadHuman(store, args[1], r)) return 1;
		Cout() << r.id << "  " << r.created << "\n";
		for(const ManagerHumanLink& l : r.links) Cout() << "  " << l.kind << ": " << l.ref << "\n";
		Cout() << "---\n" << r.text;
		if(r.text.IsEmpty() || r.text.Right(1) != "\n") Cout() << "\n";
		return 0;
	}

	if(action == "add" && args.GetCount() >= 2) {
		String text = args[1] == "-" ? ReadAllStdin() : args[1];
		if(text.IsEmpty()) {
			Cerr() << "Manager: empty human-input text\n";
			return 1;
		}
		ManagerHumanRecord r;
		r.id = Format("H%04d", NextHumanNumber(store));
		r.created = Stamp();
		r.text = text;
		for(int i = 2; i < args.GetCount(); i++) {
			ManagerHumanLink l;
			if(!ParseLink(store, args[i], l)) return 1;
			r.links.Add(pick(l));
		}
		String path = HumanPath(store, r.id);
		if(!RealizeDirectory(HumanDir(store)) || !StoreAsJsonFile(r, path, true)) {
			Cerr() << "Manager: cannot write " << path << "\n";
			return 1;
		}
		// Verbatim guarantee: the stored text must read back byte-for-byte.
		ManagerHumanRecord check;
		if(!LoadHuman(store, r.id, check) || check.text != text) {
			FileDelete(path);
			Cerr() << "Manager: stored text did not round-trip; record removed\n";
			return 1;
		}
		Cout() << r.id << "\n";
		return 0;
	}

	if(action == "link" && args.GetCount() >= 3) {
		ManagerHumanRecord r;
		if(!LoadHuman(store, args[1], r)) return 1;
		for(int i = 2; i < args.GetCount(); i++) {
			ManagerHumanLink l;
			if(!ParseLink(store, args[i], l)) return 1;
			bool dup = false;
			for(const ManagerHumanLink& e : r.links)
				if(e.kind == l.kind && e.ref == l.ref) dup = true;
			if(!dup) r.links.Add(pick(l));
		}
		if(!StoreAsJsonFile(r, HumanPath(store, r.id), true)) {
			Cerr() << "Manager: cannot write record " << r.id << "\n";
			return 1;
		}
		Cout() << r.id << " links=" << r.links.GetCount() << "\n";
		return 0;
	}

	return Usage();
}

END_UPP_NAMESPACE
