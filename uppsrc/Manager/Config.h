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

bool ManagerLoadScanRoots(Vector<ManagerScanRoot>& roots);   // dirs are expanded (~)
bool ManagerLoadRoot(String& root);
bool ManagerLoadRoot(String& root, bool& has_configured_root);
int CmdConfig(const Vector<String>& args);

#endif
