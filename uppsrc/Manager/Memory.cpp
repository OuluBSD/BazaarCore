#include "Manager.h"

NAMESPACE_UPP

namespace {
struct MemoryRecord {
	String name;
	String text;
	void Jsonize(JsonIO& json) { json("name", name)("text", text); }
};

// Encode every byte so names are reversible and never become path components.
String MemoryFileName(const String& name) {
	static const char hex[] = "0123456789abcdef";
	String out;
	for(int i = 0; i < name.GetCount(); i++) {
		byte c = (byte)name[i];
		out.Cat(hex[c >> 4]);
		out.Cat(hex[c & 15]);
	}
	return out + ".json";
}
}

int CmdMemory(ManagerStore& store, const Vector<String>& args) {
	if(args.GetCount() < 2) {
		Cerr() << "usage: Manager memory {add|set|get|delete} <org/repo> <name> [text]\n"
		       << "       Manager memory list <org/repo>\n";
		return 1;
	}
	String action = args[0];
	String project = store.ResolveProjectSlug(args[1]);
	if(project.IsEmpty()) {
		Cerr() << "Manager: project not found: " << args[1] << "\n";
		return 1;
	}
	String dir = AppendFileName(AppendFileName(store.RootDir(), project), "memory");
	if(action == "list" && args.GetCount() == 2) {
		Vector<String> names;
		FindFile ff(AppendFileName(dir, "*.json"));
		while(ff) {
			if(ff.IsFile()) {
				MemoryRecord record;
				if(!LoadFromJson(record, LoadFile(ff.GetPath()))) {
					Cerr() << "Manager: cannot read " << ff.GetPath() << "\n";
					return 1;
				}
				names.Add(record.name);
			}
			ff.Next();
		}
		Sort(names);
		for(const String& name : names) Cout() << name << "\n";
		return 0;
	}
	bool write = action == "add" || action == "set";
	if((!write && action != "get" && action != "delete") ||
	   args.GetCount() != (write ? 4 : 3) || args[2].IsEmpty()) {
		Cerr() << "Manager: invalid memory command; see Manager --help\n";
		return 1;
	}
	String path = AppendFileName(dir, MemoryFileName(args[2]));
	bool exists = FileExists(path);
	if(action == "add" && exists) {
		Cerr() << "Manager: memory already exists: " << args[2] << "\n";
		return 1;
	}
	if(action != "add" && !exists) {
		Cerr() << "Manager: memory not found: " << args[2] << "\n";
		return 1;
	}
	if(action == "delete") {
		if(!FileDelete(path)) { Cerr() << "Manager: cannot delete " << path << "\n"; return 1; }
		return 0;
	}
	if(action == "get") {
		MemoryRecord record;
		if(!LoadFromJson(record, LoadFile(path)) || record.name != args[2]) {
			Cerr() << "Manager: invalid memory: " << path << "\n";
			return 1;
		}
		Cout() << record.text;
		return 0;
	}
	MemoryRecord record;
	record.name = args[2];
	record.text = args[3];
	if(!RealizeDirectory(dir) || !StoreAsJsonFile(record, path, true)) {
		Cerr() << "Manager: cannot write " << path << "\n";
		return 1;
	}
	return 0;
}

END_UPP_NAMESPACE
