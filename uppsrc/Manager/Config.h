#ifndef _Manager_Config_h_
#define _Manager_Config_h_

String ManagerConfigPath();
bool ManagerLoadRoot(String& root);
int CmdConfig(const Vector<String>& args);

#endif
