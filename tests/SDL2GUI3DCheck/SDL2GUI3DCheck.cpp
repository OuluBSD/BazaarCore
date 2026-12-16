#include <CtrlLib/CtrlLib.h>

#ifndef PLATFORM_SDL2GUI3D
#error SDL2GUI3D package did not select the CtrlCore backend
#endif

#ifndef flagVIRTUALGUI
#error SDL2GUI3D package did not enable the VirtualGui path
#endif

using namespace Upp;

static bool s_main_hook_called;

static void SDL2GUI3DCheckMainHook()
{
	s_main_hook_called = true;
}

#undef GUI_APP_MAIN_HOOK
#define GUI_APP_MAIN_HOOK SDL2GUI3DCheckMainHook();

GUI_APP_MAIN
{
	SetExitCode(s_main_hook_called ? 0 : 1);
}
