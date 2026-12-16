#ifndef _SDL2GUI3D_SDL2GUI3D_h
#define _SDL2GUI3D_SDL2GUI3D_h

#include <VirtualGui/VirtualGui.h>
#include <GLDraw/GLDraw.h>
#include <VirtualGui3D/VirtualGui3D.h>

#include <SDL2/SDL.h>

namespace UPP {
	
struct SDL2GUI3D : VirtualGui, VirtualGui3D {
	dword               GetOptions() override;
	Size                GetSize() override;
	dword               GetMouseButtons() override;
	dword               GetModKeys() override;
	bool                IsMouseIn() override;
	bool                ProcessEvent(bool *quit) override;
	void                WaitEvent(int ms) override;
	bool                IsWaitingEvent() override;
	void                WakeUpGuiThread() override;
	void                SetMouseCursor(const Image& image) override;
	void                Quit() override;
	SystemDraw&         BeginDraw() override;
	void                CommitDraw() override;

	bool                Poll(CtrlEvent& event) override;
	void                SetTitle(String title) override;
	uint32              GetTickCount() override;

	SDL_Window   *win;
	SDL_GLContext glcontext;
	int64         serial;
	GLDraw        gldraw;
	SystemDraw    sysdraw;

	void Attach(SDL_Window *win, SDL_GLContext glcontext);
	void Detach();

	bool Create(const Rect& rect, const char *title);
	void Destroy();
	
	SDL2GUI3D();
	~SDL2GUI3D();
};


#if defined(PLATFORM_SDL2GUI3D)
inline void SDL2GUI3DAppInit(int argc, char **argv, char **envptr)
{
#ifdef PLATFORM_WIN32
	AppInit__(argc, (const char **)argv);
#else
	AppInit__(argc, (const char **)argv, (const char **)envptr);
#endif
}

#ifdef PLATFORM_WIN32
#define SDL2GUI3D_MAIN_SIGNATURE int main(int argc, char **argv)
#define SDL2GUI3D_APP_INIT UPP::SDL2GUI3DAppInit(argc, argv, NULL)
#else
#define SDL2GUI3D_MAIN_SIGNATURE int main(int argc, char **argv, char **envptr)
#define SDL2GUI3D_APP_INIT UPP::SDL2GUI3DAppInit(argc, argv, envptr)
#endif

#define GUI_APP_MAIN \
void GuiMainFn_(); \
\
SDL2GUI3D_MAIN_SIGNATURE {\
	SDL2GUI3D_APP_INIT; \
	GUI_APP_MAIN_HOOK \
	SDL2GUI3D gui; \
	if(!gui.Create(Rect(0, 0, 1920, 1000), "Virtual Gui Test")) return 1; \
	VirtualGui3DPtr = &gui; \
	UPP::RunVirtualGui(gui, GuiMainFn_); \
	VirtualGui3DPtr = NULL; \
	UPP::Ctrl::ShutdownThreads(); \
	UPP::AppExit__(); \
	return ::UPP::GetExitCode(); \
} \
\
void GuiMainFn_()
#endif


}

#endif
