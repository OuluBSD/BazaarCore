#ifndef _EditorCommon_ProjectPaths_h_
#define _EditorCommon_ProjectPaths_h_

// Headless project and platform path helpers for the gamescreen project layout.
// Vendored from ai-upp EditorCommon (the consumers' subset only). No GUI, no capture.

#include <Core/Core.h>

namespace Upp {

struct ProjectPlatform : public Moveable<ProjectPlatform> {
	String name;
	int max_instances = 1;
	void Jsonize(JsonIO& jio) { jio("name", name)("max_instances", max_instances); }
};

struct ProjectFile {
	String name;
	Vector<ProjectPlatform> platforms;
	String common_code;
	VectorMap<String, String> settings;
	void Jsonize(JsonIO& jio) { jio("name", name)("platforms", platforms)("common_code", common_code)("settings", settings); }
};

String GetProjectsRootPath();
String GetProjectDirPath(const String& project_name);
String GetProjectPlatformsDirPath(const String& project_name);
String GetProjectCommonCodePath(const String& project_name);
String GetPlatformCodePath(const String& project_name, const String& platform_name);
String GetProjectThemePath(const String& project_name, const String& platform_name);
String GetProjectSettingString(const String& project_name, const String& setting_key);
String ResolveProjectSettingPath(const String& project_name, const String& setting_key);
String GetPlatformLocalLoopScriptPath(const String& project_name, const String& platform_name);
String ResolveProjectLocalLoopScriptPath(const String& project_name);
String LoadProjectCommonCode(const String& project_name, const String& json_fallback);
String LoadPlatformCode(const String& project_name, const String& platform_name, const String& json_fallback);

} // namespace Upp

#endif
