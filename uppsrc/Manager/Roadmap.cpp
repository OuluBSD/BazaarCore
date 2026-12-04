#include "Manager.h"

NAMESPACE_UPP

namespace {
bool VersionValid(const String& s) {
 Vector<String> p = Split(s, '.');
 if(p.GetCount() != 3) return false;
 for(const String& x : p) {
  if(x.IsEmpty()) return false;
  for(int i = 0; i < x.GetCount(); i++) if(x[i] < '0' || x[i] > '9') return false;
 }
 return true;
}
String RoadmapFile(ManagerStore& store, const String& project, const String& version) {
 return AppendFileName(AppendFileName(AppendFileName(store.RootDir(), project), "roadmap"), version + ".json");
}
}

int CmdRoadmap(ManagerStore& store, const Vector<String>& args) {
 if(args.GetCount() < 2) {
  Cerr() << "usage: Manager roadmap {add|list|show|link|unlink} <org/project> [major.minor-group.minor] [task-seq]\n";
  return 1;
 }
 String action = args[0];
 String project = store.ResolveProjectSlug(args[1]);
 if(project.IsEmpty()) { Cerr() << "Manager: project not found: " << args[1] << "\n"; return 1; }
 if(action == "list") {
  if(args.GetCount() != 2) return 1;
  String dir = AppendFileName(AppendFileName(store.RootDir(), project), "roadmap");
  Vector<String> names;
  FindFile ff(AppendFileName(dir, "*.json"));
  while(ff) { if(ff.IsFile()) names.Add(GetFileTitle(ff.GetName())); ff.Next(); }
  Sort(names);
  for(const String& name : names) Cout() << name << "\n";
  return 0;
 }
 if(args.GetCount() < 3 || !VersionValid(args[2])) { Cerr() << "Manager: version must be major.minor-group.minor with numeric components\n"; return 1; }
 String path = RoadmapFile(store, project, args[2]);
 if(action == "add") {
  if(args.GetCount() != 3 || FileExists(path)) { Cerr() << "Manager: version already exists or invalid arguments\n"; return 1; }
  Vector<String> parts = Split(args[2], '.');
  RoadmapVersion v; v.project = project; v.major = parts[0]; v.minor_group = parts[1]; v.minor = parts[2];
  if(!RealizeDirectory(GetFileDirectory(path)) || !StoreAsJsonFile(v, path, true)) { Cerr() << "Manager: cannot write " << path << "\n"; return 1; }
  return 0;
 }
 RoadmapVersion v;
 if(!FileExists(path) || !LoadFromJson(v, LoadFile(path))) { Cerr() << "Manager: cannot read version " << path << "\n"; return 1; }
 if(action == "show") {
  if(args.GetCount() != 3) return 1;
  Cout() << project << " " << args[2] << "\n";
  for(int seq : v.tasks) {
   const Task* task = store.FindTask(project, seq);
   if(task) Cout() << "[" << (task->status == "done" ? "x" : " ") << "] " << seq << " " << task->title << "\n";
   else Cout() << "[?] " << seq << " (missing task)\n";
  }
  return 0;
 }
 if(action == "link" || action == "unlink") {
  if(args.GetCount() != 4) return 1;
  String id = args[3];
  for(int i = 0; i < id.GetCount(); i++) if(id[i] < '0' || id[i] > '9') return 1;
  int seq = ScanInt(id);
  if(seq <= 0) return 1;
  int at = FindIndex(v.tasks, seq);
  if(action == "link") {
   if(!store.FindTask(project, seq)) { Cerr() << "Manager: task not found\n"; return 1; }
   if(at >= 0) { Cerr() << "Manager: task already linked\n"; return 1; }
   v.tasks.Add(seq);
  } else {
   if(at < 0) { Cerr() << "Manager: task is not linked\n"; return 1; }
   v.tasks.Remove(at);
  }
  if(!StoreAsJsonFile(v, path, true)) { Cerr() << "Manager: cannot write " << path << "\n"; return 1; }
  return 0;
 }
 Cerr() << "Manager: unknown roadmap action " << action << "\n";
 return 1;
}
END_UPP_NAMESPACE
