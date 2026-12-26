#include "Manager.h"

NAMESPACE_UPP

struct ManagerConfig {
    String root;
    Vector<ManagerScanRoot> scan_roots;
    void Jsonize(JsonIO& json) { json("root", root)("scan_roots", scan_roots); }
};

static String ExpandRoot(String path) {
    if(path == "~") return GetHomeDirectory();
    if(path.StartsWith("~/")) return AppendFileName(GetHomeDirectory(), path.Mid(2));
    return NormalizePath(path);
}

// Machine-local only: scan roots are never kept in the repository.
// One shared path for every Manager binary (CLI, REPL, ManagerApp GUI and TUI).
// ConfigFile("") is keyed by the executable name, so it cannot be used for the
// shared path. Older builds' shared and executable-keyed files remain read-only fallbacks.
// MANAGER_CONFIG_PATH redirects the whole config (read + write) for hermetic
// sandboxes; when it is set, legacy fallbacks are skipped so the override is
// authoritative.
String ManagerConfigPath() {
    String override = TrimBoth(GetEnv("MANAGER_CONFIG_PATH"));
    if(!override.IsEmpty())
        return ExpandRoot(override);
    return AppendFileName(AppendFileName(GetHomeDirectory(), ".config"), "manager/config.json");
}

static String PreviousSharedConfigPath() {
    return AppendFileName(AppendFileName(AppendFileName(GetHomeDirectory(), ".config"), "u++"), "manager/config.json");
}

static String LegacyExecutableConfigPath() {
    return AppendFileName(ConfigFile(""), "config.json");
}

static bool HasConfigOverride() {
    return !TrimBoth(GetEnv("MANAGER_CONFIG_PATH")).IsEmpty();
}

static bool ReadConfig(ManagerConfig& cfg) {
    String path = ManagerConfigPath();
    if(!FileExists(path)) {
        if(HasConfigOverride())
            return true;   // the override is authoritative; never fall back to home configs
        String legacy = PreviousSharedConfigPath();
        if(!FileExists(legacy))
            legacy = LegacyExecutableConfigPath();
        if(!FileExists(legacy))
            return true;
        path = legacy;   // read-only fallback; the next write goes to ManagerConfigPath()
    }
    if(!LoadFromJson(cfg, LoadFile(path))) {
        Cerr() << "Manager: invalid configuration: " << path << "\n";
        return false;
    }
    return true;
}

static bool WriteConfig(const ManagerConfig& cfg) {
    String path = ManagerConfigPath();
    if(!RealizeDirectory(GetFileFolder(path)) || !StoreAsJsonFile(cfg, path, true)) {
        Cerr() << "Manager: cannot write configuration: " << path << "\n";
        return false;
    }
    return true;
}

bool ManagerLoadRoot(String& root, bool& has_configured_root) {
    root = AppendFileName(GetHomeDirectory(), "Plans");
    has_configured_root = false;
    ManagerConfig cfg;
    if(!ReadConfig(cfg)) return false;
    if(!cfg.root.IsEmpty()) {
        root = ExpandRoot(cfg.root);
        has_configured_root = true;
    }
    return true;
}

bool ManagerLoadRoot(String& root) {
    bool has_configured_root;
    return ManagerLoadRoot(root, has_configured_root);
}

bool ManagerLoadScanRoots(Vector<ManagerScanRoot>& roots) {
    roots.Clear();
    ManagerConfig cfg;
    if(!ReadConfig(cfg)) return false;
    for(ManagerScanRoot& r : cfg.scan_roots) {
        ManagerScanRoot e;
        e.dir = ExpandRoot(r.dir);
        e.org = r.org;
        roots.Add(pick(e));
    }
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
        if(!ReadConfig(cfg)) return 1;
        cfg.root = ExpandRoot(args[2]);
        if(!WriteConfig(cfg)) return 1;
        Cout() << "root = " << cfg.root << "\n";
        return 0;
    }
    if(args.GetCount() >= 2 && args[0] == "scan") {
        ManagerConfig cfg;
        if(!ReadConfig(cfg)) return 1;
        if(args.GetCount() == 2 && args[1] == "list") {
            if(cfg.scan_roots.IsEmpty())
                Cout() << "(no scan roots; add one with: Manager config scan add <dir> <org>)\n";
            for(const ManagerScanRoot& r : cfg.scan_roots)
                Cout() << r.org << "  " << r.dir << "\n";
            return 0;
        }
        if(args.GetCount() == 4 && args[1] == "add" && !args[2].IsEmpty() && !args[3].IsEmpty()) {
            String dir = ExpandRoot(args[2]);
            Vector<ManagerScanRoot> keep;
            for(ManagerScanRoot& r : cfg.scan_roots)
                if(ExpandRoot(r.dir) != dir)
                    keep.Add(pick(r));
            ManagerScanRoot n;
            n.dir = args[2];
            n.org = args[3];
            keep.Add(pick(n));
            cfg.scan_roots = pick(keep);
            if(!WriteConfig(cfg)) return 1;
            Cout() << "scan root " << args[3] << " = " << dir << "\n";
            return 0;
        }
        if(args.GetCount() == 3 && args[1] == "remove") {
            String dir = ExpandRoot(args[2]);
            Vector<ManagerScanRoot> keep;
            for(ManagerScanRoot& r : cfg.scan_roots)
                if(ExpandRoot(r.dir) != dir)
                    keep.Add(pick(r));
            cfg.scan_roots = pick(keep);
            if(!WriteConfig(cfg)) return 1;
            Cout() << "removed scan root " << dir << "\n";
            return 0;
        }
    }
    Cerr() << "usage: Manager config get root | config set root <path>\n"
           << "       Manager config scan list | scan add <dir> <org> | scan remove <dir>\n";
    return 1;
}

END_UPP_NAMESPACE
