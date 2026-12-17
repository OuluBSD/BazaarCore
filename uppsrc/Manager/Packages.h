#ifndef _Manager_Packages_h_
#define _Manager_Packages_h_

// U++ package catalog: packages are <title>/<title>.upp inside a project's repository.
// The catalog is filled by `scan packages` and written back to the .upp file by `sync package`.
//   list    package <project>                        numbered, ordered by priority score
//   print   package <project> <idx|title>
//   set     package <project> <idx|title> <field> <value> [note]
//                   fields: description, color (R,G,B), status, urgency, strategy
//   scan    packages [--dry-run]                     adds new packages from the configured scan roots
//   sync    package  <project> [<title>]             writes description and color into the .upp file
// Repository paths come from the local scan-root config: <scan-root-dir>/<repo>.

// ~/<org>/<repo> for a project slug; empty if the slug has no org part.
String ManagerRepoDir(const String& project_slug);

// Priority score: urgency + strategy, unset counts as 5. Lower = sooner.
int ManagerPackageScore(const Package& p);

// Reads description and colour from the description line of a .upp file.
bool ManagerReadUpp(const String& upp_path, String& description, String& color);

// Rewrites the description line of a .upp file. Refuses text the .upp format cannot hold.
bool ManagerWriteUpp(const String& upp_path, const String& description, const String& color, String& err);

int CmdListPackages (ManagerStore& store, const Vector<String>& args);
int CmdPrintPackage (ManagerStore& store, const Vector<String>& args);
int CmdSetPackage   (ManagerStore& store, const Vector<String>& args);
int CmdScanPackages (ManagerStore& store, const Vector<String>& args);
int CmdSyncPackage  (ManagerStore& store, const Vector<String>& args);

#endif
