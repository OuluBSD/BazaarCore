#include "Manager.h"

NAMESPACE_UPP

struct ManagerConfig {
    String root;
    Vector<ManagerScanRoot> scan_roots;
    Vector<ManagerRootBinding> roots;   // per-org Plans roots; absent in old files => empty
    String remote;                      // e.g. "sblo@192.168.1.57"; empty = local manager
    void Jsonize(JsonIO& json) { json("root", root)("scan_roots", scan_roots)("roots", roots)("remote", remote); }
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

bool ManagerLoadRootBindings(Vector<ManagerRootBinding>& out) {
    out.Clear();
    ManagerConfig cfg;
    if(!ReadConfig(cfg)) return false;
    for(ManagerRootBinding& b : cfg.roots) {
        // Old builds wrote 'roots' as an object ({private,public}); the tolerant
        // parse yields blank entries -- drop those instead of showing dead lines.
        if(TrimBoth(b.org).IsEmpty() || TrimBoth(ExpandRoot(b.dir)).IsEmpty())
            continue;
        ManagerRootBinding e;
        e.org = b.org;
        e.dir = ExpandRoot(b.dir);
        out.Add(pick(e));
    }
    return true;
}

bool ManagerBindOrgRoot(const String& org, const String& dir, String& error) {
    String o = TrimBoth(org);
    String d = TrimBoth(dir);
    if(o.IsEmpty()) {
        error = "empty organization";
        return false;
    }
    if(d.IsEmpty()) {
        error = "empty root directory";
        return false;
    }
    d = ExpandRoot(d);
    ManagerConfig cfg;
    if(!ReadConfig(cfg)) {
        error = "cannot read configuration";
        return false;
    }
    bool replaced = false;
    for(int i = 0; i < cfg.roots.GetCount(); i++) {
        if(cfg.roots[i].org == o) {
            cfg.roots[i].dir = d;   // duplicate org replaces its previous dir
            replaced = true;
            break;
        }
    }
    if(!replaced) {
        ManagerRootBinding b;
        b.org = o;
        b.dir = d;
        cfg.roots.Add(pick(b));
    }
    if(!WriteConfig(cfg)) {
        error = "cannot write configuration";
        return false;
    }
    return true;
}

bool ManagerUnbindOrgRoot(const String& org, String& error) {
    String o = TrimBoth(org);
    if(o.IsEmpty()) {
        error = "empty organization";
        return false;
    }
    ManagerConfig cfg;
    if(!ReadConfig(cfg)) {
        error = "cannot read configuration";
        return false;
    }
    bool found = false;
    Vector<ManagerRootBinding> keep;
    for(int i = 0; i < cfg.roots.GetCount(); i++) {
        if(cfg.roots[i].org == o) {
            found = true;
            continue;
        }
        keep.Add(pick(cfg.roots[i]));
    }
    if(!found) {
        error = Format("no root is bound to '%s'", o);
        return false;
    }
    cfg.roots = pick(keep);
    if(!WriteConfig(cfg)) {
        error = "cannot write configuration";
        return false;
    }
    return true;
}

String ManagerRemoteHost() {
    ManagerConfig cfg;
    if(!ReadConfig(cfg)) return String();
    return TrimBoth(cfg.remote);
}

String ManagerRootForOrg(const String& org) {
    String o = TrimBoth(org);
    if(!o.IsEmpty()) {
        Vector<ManagerRootBinding> roots;
        if(ManagerLoadRootBindings(roots)) {
            for(int i = 0; i < roots.GetCount(); i++) {
                if(roots[i].org == o && !roots[i].dir.IsEmpty())
                    return roots[i].dir;
            }
        }
    }
    String root;
    ManagerLoadRoot(root);   // default: configured root, else ~/Plans
    return root;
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
    if(args.GetCount() == 2 && args[0] == "get" && args[1] == "roots") {
        String root;
        if(!ManagerLoadRoot(root)) return 1;
        Cout() << root << "\n";
        Vector<ManagerRootBinding> roots;
        if(!ManagerLoadRootBindings(roots)) return 1;
        for(const ManagerRootBinding& b : roots)
            Cout() << b.org << " -> " << b.dir << "\n";
        String remote = ManagerRemoteHost();
        if(!remote.IsEmpty())
            Cout() << "remote = " << remote << " (data served remotely)\n";
        return 0;
    }
    if(args.GetCount() == 3 && args[0] == "set" && args[1] == "remote") {
        ManagerConfig cfg;
        if(!ReadConfig(cfg)) return 1;
        String host = TrimBoth(args[2]);
        if(host == "-" || host == "off")
            host = String();
        cfg.remote = host;
        if(!WriteConfig(cfg)) return 1;
        Cout() << (host.IsEmpty() ? String("remote cleared (local manager)\n")
                                  : Format("remote = %s\n", host));
        return 0;
    }
    if(args.GetCount() == 2 && args[0] == "get" && args[1] == "remote") {
        String remote = ManagerRemoteHost();
        Cout() << (remote.IsEmpty() ? String("(none; local manager)\n") : Format("%s\n", remote));
        return 0;
    }
    if(args.GetCount() == 3 && args[0] == "bind" && !args[1].IsEmpty() && !args[2].IsEmpty()) {
        String error;
        if(!ManagerBindOrgRoot(args[1], args[2], error)) {
            Cerr() << "Manager: " << error << "\n";
            return 1;
        }
        Cout() << "bound " << TrimBoth(args[1]) << " -> " << ExpandRoot(TrimBoth(args[2])) << "\n";
        return 0;
    }
    if(args.GetCount() == 2 && args[0] == "unbind" && !args[1].IsEmpty()) {
        String error;
        if(!ManagerUnbindOrgRoot(args[1], error)) {
            Cerr() << "Manager: " << error << "\n";
            return 1;
        }
        Cout() << "unbound " << TrimBoth(args[1]) << "\n";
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
           << "       Manager config get roots\n"
           << "       Manager config get remote | config set remote <host|->\n"
           << "       Manager config bind <org> <dir> | config unbind <org>\n"
           << "       Manager config scan list | scan add <dir> <org> | scan remove <dir>\n";
    return 1;
}

END_UPP_NAMESPACE
