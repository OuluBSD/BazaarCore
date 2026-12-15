#include <Core/Core.h>
#include <CtrlLib/CtrlLib.h>
#include <Ctrl/Easing/Easing.h>
using namespace Upp;

static int g_fail = 0;

static void Check(bool ok, const char *name)
{
	Cout() << (ok ? "PASS: " : "FAIL: ") << name << "\n";
	if(!ok)
		g_fail++;
}

static void CheckCtrlTransition()
{
	Ctrl ctrl;
	ctrl.SetTransitionMode(Ctrl::TRANSITION_FLIP_H);
	ctrl.SetTransitionCurve(Ctrl::TRANSITION_EASE_OUT_CUBIC);
	ctrl.SetTransitionDuration(160);
	ctrl.StartTransition();
	Check(ctrl.IsTransitionRunning(), "StartTransition starts an enabled transition");
	Check(ctrl.GetTransitionValue() == 0.0, "transition starts at zero");

	int wait_start = msecs();
	while(ctrl.GetTransitionValue() == 0.0 && msecs(wait_start) < 1000)
		Ctrl::ProcessEvents();
	Check(ctrl.GetTransitionValue() > 0.0 && ctrl.GetTransitionValue() < 1.0,
	      "transition reports intermediate eased progress");

	while(ctrl.IsTransitionRunning())
		Ctrl::ProcessEvents();
	Check(!ctrl.IsTransitionRunning(), "transition completes");
	Check(ctrl.GetTransitionValue() == 1.0, "completed transition ends at one");

	ctrl.SetTransitionDuration(500);
	ctrl.StartTransition();
	ctrl.StopTransition();
	Check(!ctrl.IsTransitionRunning() && ctrl.GetTransitionValue() == 1.0,
	      "StopTransition cancels and settles at one");

	ctrl.SetTransitionDuration(500);
	ctrl.StartTransition();
	ctrl.SetTransitionMode(Ctrl::TRANSITION_NONE);
	Check(!ctrl.IsTransitionRunning() && ctrl.GetTransitionValue() == 1.0,
	      "switching to TRANSITION_NONE cancels an active transition");
	ctrl.StartTransition();
	Check(!ctrl.IsTransitionRunning() && ctrl.GetTransitionValue() == 1.0,
	      "TRANSITION_NONE completes immediately");

	ctrl.SetTransitionMode(Ctrl::TRANSITION_FLIP_H);
	ctrl.SetTransitionDuration(0);
	ctrl.StartTransition();
	Check(!ctrl.IsTransitionRunning() && ctrl.GetTransitionValue() == 1.0,
	      "zero-duration transition completes immediately");
}

GUI_APP_MAIN
{
	Check(EaseLinear(0.5) == 0.5, "linear easing midpoint");
	Check(EaseInCubic(0.5) == 0.125, "ease-in cubic midpoint");
	Check(EaseOutCubic(0.5) == 0.875, "ease-out cubic midpoint");
	Check(EaseInOutCubic(0.5) == 0.5, "ease-in-out cubic midpoint");
	CheckCtrlTransition();

	Cout() << "EaseOutCubic: " << EaseOutCubic(0.0) << " " << EaseOutCubic(0.25) << " "
	       << EaseOutCubic(0.5) << " " << EaseOutCubic(0.75) << " " << EaseOutCubic(1.0) << "\n";

	Tween tween;
	tween.Start(200,
		EaseOutCubic,
		[](double v) { Cout() << "step: " << v << "\n"; },
		[] { Cout() << "done\n"; });

	while(tween.IsRunning())
		Ctrl::ProcessEvents();

	Cout() << "exiting cleanly\n";
	SetExitCode(g_fail == 0 ? 0 : 1);
}
