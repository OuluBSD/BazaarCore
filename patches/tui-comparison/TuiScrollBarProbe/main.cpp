#include <Ctrl/Lib/CtrlLib.h>
#include <Ctrl/Core/TuiFontSys.h>
using namespace Upp;
struct Probe : TopWindow {
 ScrollBar bars[6];
 ScrollBar horizontal[3];
 Probe() {
  SetRect(0, 0, 640, 400);
  Size c = TuiCellSize();
  for(int i = 0; i < 6; i++) {
   Add(bars[i].LeftPos((4+i*8)*c.cx, c.cx).TopPos(3*c.cy, 12*c.cy));
   int total = i < 3 ? 10 : 1000;
   int page = i < 3 ? 4 : 100;
   int index = i % 3;
   bars[i].Set(index == 0 ? 0 : index == 1 ? (total-page)/2 : total-page, page, total);
   bars[i].WhenScroll << [=] { Refresh(); };
  }
  for(int i = 0; i < 3; i++) {
   horizontal[i].Horz();
   Add(horizontal[i].LeftPos((4+i*18)*c.cx, 12*c.cx).TopPos(17*c.cy, c.cy));
   horizontal[i].Set(i * 3, 4, 10);
  }
 }
 void Paint(Draw& w) override {
  Size c = TuiCellSize();
  w.DrawText(0, 20*c.cy, "SCROLLBAR READY", Monospace(14), White());
  w.DrawText(0, 21*c.cy, Format("DRAG VALUE=%d", bars[0].Get()), Monospace(14), White());
 }
 bool Key(dword key, int) override { if(key == 'q') { Close(); return true; } return false; }
};
GUI_APP_MAIN { Probe().Run(); }
