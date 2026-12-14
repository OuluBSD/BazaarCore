#ifndef _Manager_Config_h_
#define _Manager_Config_h_

String ManagerConfigPath();
struct ManagerRoots {
	String private_root;
	String public_root;
};
bool ManagerLoadRoots(ManagerRoots& roots);
int CmdConfig(const Vector<String>& args);

#endif
