#ifndef _Manager_Config_h_
#define _Manager_Config_h_

String ManagerConfigPath();

// A directory whose subdirectories are repositories, and the organisation (project prefix) they belong to.
// Example (set per machine with `Manager config scan add <dir> <org>`): { "~/work/src", "myorg" }.
// The list lives only in the local config file, never in code or in the repository.
struct ManagerScanRoot : Moveable<ManagerScanRoot> {
    String dir;
    String org;
    void Jsonize(JsonIO& json) { json("dir", dir)("org", org); }
};

// Binds one organisation's projects to their own Plans root. Unbound orgs
// keep resolving through the legacy single 'root'.
struct ManagerRootBinding : Moveable<ManagerRootBinding> {
    String org;
    String dir;
    void Jsonize(JsonIO& json) { json("org", org)("dir", dir); }
};

bool ManagerLoadScanRoots(Vector<ManagerScanRoot>& roots);   // dirs are expanded (~)
bool ManagerLoadRoot(String& root);
bool ManagerLoadRoot(String& root, bool& has_configured_root);
bool ManagerLoadRootBindings(Vector<ManagerRootBinding>& out);   // dirs are expanded (~)
bool ManagerBindOrgRoot(const String& org, const String& dir, String& error);
bool ManagerUnbindOrgRoot(const String& org, String& error);
String ManagerRootForOrg(const String& org);   // binding's dir, else the default root
// Set via `Manager config set remote <host>`; empty = local manager. When non-empty
// every CLI invocation marks itself as running against remotely-served data roots.
String ManagerRemoteHost();
int CmdConfig(const Vector<String>& args);

#endif
