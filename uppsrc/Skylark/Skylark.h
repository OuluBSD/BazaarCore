#ifndef _Skylark_Skylark_h
#define _Skylark_Skylark_h

#include <Sql/Sql.h>

namespace Upp {
	
namespace Ini {
extern IniBool skylark_log;
};

String GetThreadName();

#define SKYLARKLOG(x) LOG_(Ini::skylark_log, GetThreadName() << ' ' << x)

class Renderer;
class Http;

struct SkylarkSessionConfig {
	String cookie;
	String dir;
	int    format;
	SqlId  table, id_column, data_column, lastwrite_column;
	int    expire;
	
	SkylarkSessionConfig();
};

struct AuthExc : Exc {
	AuthExc(const String& s) : Exc(s) {}
};

struct BadRequestExc : Exc {};

struct TemplateExc : Exc {
	TemplateExc(const String& s) : Exc(s) {}
};

struct SkylarkConfig {
	String                    root;
	VectorMap<String, String> view_var;
	String                    path;
	String                    static_dir;
	SkylarkSessionConfig      session;
	int                       threads;
	int                       port;
	String                    ip;
	int                       prefork;
	int                       timeout;
	bool                      use_caching;
	int                       caching;
};

// Per-request site roots: a seam for embedding gateways (e.g. WebEngine). The
// gateway sets them on its request thread before dispatch and clears them
// afterwards. When unset, template and static lookup use the app-global
// SkylarkConfig::path, exactly as before.
class SkylarkSiteRoots {
public:
	static void   Set(const String& template_root, const String& static_root);
	static void   Clear();
	static bool   IsOverridden();
	static String TemplateRoot();   // override, else SkylarkApp::Config().path
	static String StaticRoot();     // override, else SkylarkApp::Config().path
	// Site-scoped static lookup, used only while a site root is set. rel must be
	// a plain relative path with an allowed static extension that names a regular
	// file inside StaticRoot(), after symlink resolution. mime receives the type.
	static bool   ResolveStatic(const String& rel, String& full, String& mime);
};

#ifdef BadRequest // X11 macro name clash
#undef BadRequest
#endif

class SkylarkApp : protected SkylarkConfig {
	TcpSocket    server;
	Mutex        accept_mutex;
	int          main_pid;
	Vector<int>  child_pid;
	bool         quit;
	

	void         ThreadRun();
	void         Broadcast(int signal);
	void         Signal(int signal);
	static void  SignalHandler(int signal);
	void         Main();

	void         FinalizeViews();

	static SkylarkApp *app;

#ifdef PLATFORM_WIN32
	static BOOL WINAPI CtrlCHandlerRoutine(DWORD dwCtrlType);
#endif

	typedef SkylarkApp CLASSNAME;
	
	friend class Http;

public:
	virtual void SigUsr1();
	
	virtual bool FilterHandler(Http& http);
	virtual void NotFound(Http& http);
	virtual void SqlError(Http& http, const SqlExc& e);
	virtual void InternalError(Http& http, const Exc& e);
	virtual void Unauthorized(Http& http, const AuthExc& e);
	virtual void BadRequest(Http& http, const BadRequestExc& e);
	virtual void TemplateError(Http& http, const TemplateExc& e);
	virtual void RequestComplete(Http& http, int duration_ms) {}

	virtual void WorkThread();
	
	void RunThread();

	void Run();

	void Quit();
	
	static SkylarkApp& TheApp();
	static const SkylarkConfig& Config();

	SkylarkApp();
	virtual ~SkylarkApp();
};

#include "Witz.h"
#include "Http.h"

};

#endif
