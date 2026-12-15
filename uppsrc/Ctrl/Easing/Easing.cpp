#include "Easing.h"

namespace Upp {

double EaseLinear(double t)
{
	return t;
}

double EaseInCubic(double t)
{
	return t * t * t;
}

double EaseOutCubic(double t)
{
	return 1.0 - pow(1.0 - t, 3.0);
}

double EaseInOutCubic(double t)
{
	return t < 0.5 ? 4.0 * t * t * t : 1.0 - pow(-2.0 * t + 2.0, 3.0) / 2.0;
}

static double ApplyTransitionCurve(Ctrl::TransitionCurve curve, double t)
{
	t = min(1.0, max(0.0, t));
	switch(curve) {
	case Ctrl::TRANSITION_EASE_IN_CUBIC:
		return EaseInCubic(t);
	case Ctrl::TRANSITION_EASE_OUT_CUBIC:
		return EaseOutCubic(t);
	case Ctrl::TRANSITION_EASE_IN_OUT_CUBIC:
		return EaseInOutCubic(t);
	default:
		return EaseLinear(t);
	}
}

void Ctrl::SetTransitionMode(TransitionMode mode)
{
	GuiLock __;
	transition_mode = mode;
	if(mode == TRANSITION_NONE)
		StopTransition();
}

void Ctrl::SetTransitionCurve(TransitionCurve curve)
{
	GuiLock __;
	transition_curve = curve;
}

void Ctrl::SetTransitionDuration(int duration_ms)
{
	GuiLock __;
	transition_duration_ms = max(0, duration_ms);
}

void Ctrl::StartTransition()
{
	GuiLock __;
	transition_timer.Kill();
	transition_running = false;
	if(transition_mode == TRANSITION_NONE || transition_duration_ms <= 0) {
		transition_value = 1.0;
		Refresh();
		return;
	}
	transition_start_ms = msecs();
	transition_value = 0.0;
	transition_running = true;
	Refresh();
	transition_timer.Set(16, [this] { TransitionTick(); });
}

void Ctrl::StopTransition()
{
	GuiLock __;
	transition_timer.Kill();
	transition_running = false;
	transition_value = 1.0;
	Refresh();
}

void Ctrl::TransitionTick()
{
	if(!transition_running)
		return;
	double progress = transition_duration_ms > 0
	                ? min(1.0, double(msecs(transition_start_ms)) / transition_duration_ms)
	                : 1.0;
	transition_value = ApplyTransitionCurve(transition_curve, progress);
	if(progress >= 1.0) {
		transition_running = false;
		transition_value = 1.0;
		transition_timer.Kill();
	}
	Refresh();
	if(transition_running)
		transition_timer.Set(16, [this] { TransitionTick(); });
}

bool Ctrl::IsTransitionRunning() const
{
	return transition_running;
}

double Ctrl::GetTransitionValue() const
{
	if(transition_running && transition_duration_ms > 0) {
		double progress = min(1.0, double(msecs(transition_start_ms)) / transition_duration_ms);
		return ApplyTransitionCurve(transition_curve, progress);
	}
	return transition_value;
}

void Tween::Start(int duration_ms_, Function<double(double)> curve_,
                   Function<void(double)> on_step_, Function<void()> on_done_)
{
	duration_ms = duration_ms_;
	curve = curve_;
	on_step = on_step_;
	on_done = on_done_;
	start_ms = msecs();
	running = true;
	DoTick();
}

void Tween::Stop()
{
	tick.Kill();
	running = false;
}

void Tween::DoTick()
{
	int elapsed = msecs(start_ms);
	double t = min(1.0, double(elapsed) / duration_ms);
	if(on_step)
		on_step(curve(t));
	if(t >= 1.0) {
		running = false;
		if(on_done)
			on_done();
	}
	else {
		tick.Set(16, [this] { DoTick(); });
	}
}

}
