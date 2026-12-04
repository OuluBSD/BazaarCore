#include "Manager.h"

NAMESPACE_UPP

struct ManagerConfig {
    String root;
    void Jsonize(JsonIO& json) { json("root", root); }
};

String ManagerConfigPath() {
    return AppendFileName(AppendFileName(AppendFileName(GetHomeDirectory(), ".config"), "manager"), "config.json");
}

static String ExpandRoot(String path) {
    if(path == "~") return GetHomeDirectory();
    if(path.StartsWith("~/")) return AppendFileName(GetHomeDirectory(), path.Mid(2));
    return NormalizePath(path);
}

bool ManagerLoadRoot(String& root) {
    root = AppendFileName(AppendFileName(GetHomeDirectory(), "SeppoPakonen"), "Plans");
    String path = ManagerConfigPath();
    if(!FileExists(path)) return true;
    ManagerConfig cfg;
    if(!LoadFromJson(cfg, LoadFile(path)) || cfg.root.IsEmpty()) {
        Cerr() << "Manager: invalid configuration: " << path << "\n";
        return false;
    }
    root = ExpandRoot(cfg.root);
    return true;
}

int CmdConfig(const Vector<String>& args) {
    if(args.GetCount() == 2 && args[0] == "get" && args[1] == "root") {
        String root;
        if(!ManagerLoadRoot(root)) return 1;
        Cout() << root << "\n";
        return 0;
    }
    if(args.GetCount() == 3 && args[0] == "set" && args[1] == "root" && !args[2].IsEmpty()) {
        ManagerConfig cfg;
        cfg.root = ExpandRoot(args[2]);
        String path = ManagerConfigPath();
        if(!RealizeDirectory(GetFileFolder(path)) || !StoreAsJsonFile(cfg, path, true)) {
            Cerr() << "Manager: cannot write configuration: " << path << "\n";
            return 1;
        }
        Cout() << "root = " << cfg.root << "\n";
        return 0;
    }
    Cerr() << "usage: Manager config get root | config set root <path>\n";
    return 1;
}

END_UPP_NAMESPACE
