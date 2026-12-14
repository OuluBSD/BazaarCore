#include "Manager.h"

NAMESPACE_UPP

struct RootConfig {
	String private_root;
	String public_root;
	void Jsonize(JsonIO& json) { json("private", private_root)("public", public_root); }
};

struct ManagerConfig {
	String root; // legacy private-root key
	RootConfig roots;
	void Jsonize(JsonIO& json) { json("root", root)("roots", roots); }
};

String ManagerConfigPath() {
    return AppendFileName(AppendFileName(AppendFileName(GetHomeDirectory(), ".config"), "manager"), "config.json");
}

static String ExpandRoot(String path) {
    if(path == "~") return GetHomeDirectory();
    if(path.StartsWith("~/")) return AppendFileName(GetHomeDirectory(), path.Mid(2));
    return NormalizePath(path);
}

bool ManagerLoadRoots(ManagerRoots& roots) {
	roots.private_root = AppendFileName(GetHomeDirectory(), "Plans");
	roots.public_root = AppendFileName(AppendFileName(GetHomeDirectory(), "OuluBSD"), "Plans");
	String path = ManagerConfigPath();
	if(!FileExists(path)) return true;
	ManagerConfig cfg;
	if(!LoadFromJson(cfg, LoadFile(path))) {
		Cerr() << "Manager: invalid configuration: " << path << "\n";
		return false;
	}
	if(!cfg.roots.private_root.IsEmpty()) roots.private_root = ExpandRoot(cfg.roots.private_root);
	else if(!cfg.root.IsEmpty()) roots.private_root = ExpandRoot(cfg.root);
	if(!cfg.roots.public_root.IsEmpty()) roots.public_root = ExpandRoot(cfg.roots.public_root);
	return true;
}

int CmdConfig(const Vector<String>& args) {
	if((args.GetCount() == 2 || args.GetCount() == 3) && args[0] == "get" && args[1] == "root") {
		ManagerRoots roots;
		if(!ManagerLoadRoots(roots)) return 1;
		String visibility = args.GetCount() == 3 ? args[2] : String("private");
		if(visibility == "private") Cout() << roots.private_root << "\n";
		else if(visibility == "public") Cout() << roots.public_root << "\n";
		else { Cerr() << "Manager: visibility must be private or public\n"; return 1; }
		return 0;
	}
	if(args.GetCount() == 2 && args[0] == "get" && args[1] == "roots") {
		ManagerRoots roots;
		if(!ManagerLoadRoots(roots)) return 1;
		Cout() << "private = " << roots.private_root << "\npublic = " << roots.public_root << "\n";
		return 0;
	}
	if((args.GetCount() == 3 || args.GetCount() == 4) && args[0] == "set" && args[1] == "root") {
		String visibility = args.GetCount() == 3 ? String("private") : args[2];
		String value = args.GetCount() == 3 ? args[2] : args[3];
		if((visibility != "private" && visibility != "public") || value.IsEmpty()) {
			Cerr() << "Manager: usage: config set root [private|public] <path>\n";
			return 1;
		}
		ManagerRoots current;
		if(!ManagerLoadRoots(current)) return 1;
		if(visibility == "private") current.private_root = ExpandRoot(value);
		else current.public_root = ExpandRoot(value);
		ManagerConfig cfg;
		cfg.roots.private_root = current.private_root;
		cfg.roots.public_root = current.public_root;
		cfg.root = current.private_root;
		String path = ManagerConfigPath();
		if(!RealizeDirectory(GetFileFolder(path)) || !StoreAsJsonFile(cfg, path, true)) {
			Cerr() << "Manager: cannot write configuration: " << path << "\n";
			return 1;
		}
		Cout() << visibility << " root = " << (visibility == "private" ? current.private_root : current.public_root) << "\n";
		return 0;
	}
	Cerr() << "usage: Manager config get roots|root [private|public] | config set root [private|public] <path>\n";
	return 1;
}

END_UPP_NAMESPACE
