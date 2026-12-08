#include "ProjectPaths.h"

namespace Upp {

String GetProjectsRootPath() { return AppendFileName(GetCurrentDirectory(), "gamescreen"); }
String GetProjectDirPath(const String& project_name) { return AppendFileName(GetProjectsRootPath(), project_name); }
String GetProjectPlatformsDirPath(const String& project_name) { return AppendFileName(GetProjectDirPath(project_name), "platforms"); }
static String GetProjectFilePath(const String& name) { return AppendFileName(GetProjectDirPath(name), "project.json"); }
static String GetPlatformsDir(const String& project_name) { return GetProjectPlatformsDirPath(project_name); }
String GetProjectCommonCodePath(const String& project_name) { return AppendFileName(GetProjectDirPath(project_name), "common.py"); }
String GetPlatformCodePath(const String& project_name, const String& platform_name) { return AppendFileName(GetPlatformsDir(project_name), platform_name + ".py"); }
String GetProjectThemePath(const String& project_name, const String& platform_name) {
	return AppendFileName(GetPlatformsDir(project_name), platform_name + ".theme.json");
}
String GetProjectSettingString(const String& project_name, const String& setting_key) {
	if (project_name.IsEmpty() || setting_key.IsEmpty())
		return String();
	String project_path = GetProjectFilePath(project_name);
	if (!FileExists(project_path))
		return String();
	ProjectFile pf;
	try {
		LoadFromJson(pf, LoadFile(project_path));
	}
	catch (...) {
		return String();
	}
	int q = pf.settings.Find(setting_key);
	if (q < 0)
		return String();
	return pf.settings[q];
}
String ResolveProjectSettingPath(const String& project_name, const String& setting_key) {
	String raw = TrimBoth(GetProjectSettingString(project_name, setting_key));
	if (raw.IsEmpty())
		return String();
	if (IsFullPath(raw))
		return raw;
	return AppendFileName(GetProjectDirPath(project_name), raw);
}
String GetPlatformLocalLoopScriptPath(const String& project_name, const String& platform_name) {
	if (project_name.IsEmpty() || platform_name.IsEmpty())
		return String();
	return AppendFileName(GetPlatformsDir(project_name), platform_name + ".local-loop.py");
}
String ResolveProjectLocalLoopScriptPath(const String& project_name) {
	return ResolveProjectSettingPath(project_name, "local_loop_script");
}
String LoadProjectCommonCode(const String& project_name, const String& json_fallback) {
	String p = GetProjectCommonCodePath(project_name);
	return FileExists(p) ? LoadFile(p) : json_fallback;
}
String LoadPlatformCode(const String& project_name, const String& platform_name, const String& json_fallback) {
	String p = GetPlatformCodePath(project_name, platform_name);
	return FileExists(p) ? LoadFile(p) : json_fallback;
}

} // namespace Upp
