#include <CtrlLib/CtrlLib.h>
#include <CtrlCore/TuiFontSys.h>
#include <CtrlCore/TuiDraw.h>
#include <CtrlCore/TuiRaster.h>
#include <CtrlCore/TuiIcon.h>
#include <CtrlCore/TuiGraphics.h>
#include <CtrlCore/TuiScreen.h>

using namespace Upp;

void Check(bool cond, const char *msg)
{
	if(!cond) {
		Cerr() << "FAILED: " << msg << "\n";
		Panic(msg);
	}
	Cout() << "OK   " << msg << "\n";
}

struct TestCustomGraphicsDriver : public TuiGraphics {
	bool displayed = false;
	virtual bool CanDisplay() const override { return true; }
	virtual bool Display(const Rect& cells, const Image& img) override { displayed = true; return true; }
	virtual void Erase(const Rect& cells) override { displayed = false; }
};

GUI_APP_MAIN
{
	StdLogSetup(LOG_COUT | LOG_FILE);
	TuiInitFontSys();
	TuiInitDraw();
	ChSysInit();

	Size cell = TuiCellSize();
	TuiScreen& screen = TheTuiScreen();
	screen.SetSize(Size(80, 25));

	bool gate_icon_registry = false;
	bool gate_nerd_fonts = false;
	bool gate_icon_draw = false;
	bool gate_toolbar_legible = false;
	bool gate_graphics_seam = false;

	// 1. Icon substitution registry (serial ID lookup & default tables)
	{
		int count = GetTuiIconRegistryCount();
		Check(count > 0, "Default icon glyph registry contains entries");

		// Arrows
		const TuiIconGlyph *g_ua = TuiFindIconGlyph(CtrlsImg::UA().GetSerialId());
		Check(g_ua && g_ua->glyph == ToUtf32("▲"), "CtrlsImg::UA substituted with ▲");

		const TuiIconGlyph *g_da = TuiFindIconGlyph(CtrlsImg::DA().GetSerialId());
		Check(g_da && g_da->glyph == ToUtf32("▼"), "CtrlsImg::DA substituted with ▼");

		const TuiIconGlyph *g_la = TuiFindIconGlyph(CtrlsImg::LA().GetSerialId());
		Check(g_la && g_la->glyph == ToUtf32("◄"), "CtrlsImg::LA substituted with ◄");

		const TuiIconGlyph *g_ra = TuiFindIconGlyph(CtrlsImg::RA().GetSerialId());
		Check(g_ra && g_ra->glyph == ToUtf32("►"), "CtrlsImg::RA substituted with ►");

		// Checkboxes
		const TuiIconGlyph *g_o0 = TuiFindIconGlyph(CtrlsImg::O0().GetSerialId());
		Check(g_o0 && g_o0->glyph == ToUtf32("☐"), "CtrlsImg::O0 substituted with ☐");

		const TuiIconGlyph *g_o1 = TuiFindIconGlyph(CtrlsImg::O1().GetSerialId());
		Check(g_o1 && g_o1->glyph == ToUtf32("☑"), "CtrlsImg::O1 substituted with ☑");

		const TuiIconGlyph *g_o2 = TuiFindIconGlyph(CtrlsImg::O2().GetSerialId());
		Check(g_o2 && g_o2->glyph == ToUtf32("▣"), "CtrlsImg::O2 substituted with ▣");

		// Radio buttons
		const TuiIconGlyph *g_s0 = TuiFindIconGlyph(CtrlsImg::S0().GetSerialId());
		Check(g_s0 && g_s0->glyph == ToUtf32("○"), "CtrlsImg::S0 substituted with ○");

		const TuiIconGlyph *g_s1 = TuiFindIconGlyph(CtrlsImg::S1().GetSerialId());
		Check(g_s1 && g_s1->glyph == ToUtf32("●"), "CtrlsImg::S1 substituted with ●");

		// Size grip
		const TuiIconGlyph *g_sg = TuiFindIconGlyph(CtrlsImg::SizeGrip().GetSerialId());
		Check(g_sg && g_sg->glyph == ToUtf32("◢"), "CtrlsImg::SizeGrip substituted with ◢");

		// Tree expanders
		const TuiIconGlyph *g_tp = TuiFindIconGlyph(CtrlImg::treeplus().GetSerialId());
		Check(g_tp && g_tp->glyph == ToUtf32("⊞"), "CtrlImg::treeplus substituted with ⊞");

		const TuiIconGlyph *g_tm = TuiFindIconGlyph(CtrlImg::treeminus().GetSerialId());
		Check(g_tm && g_tm->glyph == ToUtf32("⊟"), "CtrlImg::treeminus substituted with ⊟");

		// Standard tool icons
		const TuiIconGlyph *g_op = TuiFindIconGlyph(CtrlImg::open().GetSerialId());
		Check(g_op && g_op->glyph == ToUtf32("▤"), "CtrlImg::open substituted with ▤");

		const TuiIconGlyph *g_sv = TuiFindIconGlyph(CtrlImg::save().GetSerialId());
		Check(g_sv && g_sv->glyph == ToUtf32("▼"), "CtrlImg::save substituted with ▼");

		const TuiIconGlyph *g_ct = TuiFindIconGlyph(CtrlImg::cut().GetSerialId());
		Check(g_ct && g_ct->glyph == ToUtf32("✂"), "CtrlImg::cut substituted with ✂");

		const TuiIconGlyph *g_un = TuiFindIconGlyph(CtrlImg::undo().GetSerialId());
		Check(g_un && g_un->glyph == ToUtf32("↶"), "CtrlImg::undo substituted with ↶");

		const TuiIconGlyph *g_rd = TuiFindIconGlyph(CtrlImg::redo().GetSerialId());
		Check(g_rd && g_rd->glyph == ToUtf32("↷"), "CtrlImg::redo substituted with ↷");

		const TuiIconGlyph *g_rm = TuiFindIconGlyph(CtrlImg::remove().GetSerialId());
		Check(g_rm && g_rm->glyph == ToUtf32("✗"), "CtrlImg::remove substituted with ✗");

		// Custom icon registration
		ImageBuffer custom_ib(16, 16);
		custom_ib[0][0] = Red();
		Image custom_img = custom_ib;
		Check(TuiFindIconGlyph(custom_img.GetSerialId()) == nullptr, "Unregistered custom icon returns nullptr");

		TuiRegisterIconGlyph(custom_img, "★", Yellow());
		const TuiIconGlyph *g_custom = TuiFindIconGlyph(custom_img.GetSerialId());
		Check(g_custom && g_custom->glyph == ToUtf32("★") && g_custom->ink == Yellow(),
		      "Custom registered icon resolves to ★ with Yellow ink");

		gate_icon_registry = true;
	}

	// 2. Nerd Fonts tier (UPP_TUI_NERDFONT=1)
	{
		// Default mode: Nerd Fonts off -> Tier 1 standard glyph
		SetTuiNerdFontMode(0);
		Check(!IsTuiNerdFontEnabled(), "Nerd font mode 0 is disabled");
		const TuiIconGlyph *g_std = TuiFindIconGlyph(CtrlImg::open().GetSerialId());
		Check(g_std && g_std->glyph == ToUtf32("▤"), "Tier 1: standard glyph returned when Nerd Fonts disabled");

		// Enable Nerd Fonts mode -> Tier 2 Nerd Font glyph
		SetTuiNerdFontMode(1);
		Check(IsTuiNerdFontEnabled(), "Nerd font mode 1 is enabled");
		const TuiIconGlyph *g_nerd = TuiFindIconGlyph(CtrlImg::open().GetSerialId());
		Check(g_nerd && g_nerd->glyph == ToUtf32("\xEF\x81\xBC"), "Tier 2: Nerd Font folder-open glyph returned when enabled");

		const TuiIconGlyph *g_nerd_save = TuiFindIconGlyph(CtrlImg::save().GetSerialId());
		Check(g_nerd_save && g_nerd_save->glyph == ToUtf32("\xEF\x83\x87"), "Tier 2: Nerd Font floppy-o glyph returned for save");

		// Restore default mode
		SetTuiNerdFontMode(0);
		const TuiIconGlyph *g_restored = TuiFindIconGlyph(CtrlImg::open().GetSerialId());
		Check(g_restored && g_restored->glyph == ToUtf32("▤"), "Tier 1 restored after resetting Nerd Font mode");

		gate_nerd_fonts = true;
	}

	// 3. Icon drawing via SystemDraw (direct cell rendering, no block downsample mush)
	{
		// Draw CtrlImg::open() at cell (5, 5) -> pixel (40, 80)
		SystemDraw w;
		w.DrawImage(5 * cell.cx, 5 * cell.cy, CtrlImg::open());

		const VTCell& c_open = screen.At(5, 5);
		Check(c_open.chr == 0x25A4, "DrawImage(CtrlImg::open) wrote exact Unicode glyph ▤ (0x25A4)");

		// Draw disabled variant DisabledImage(CtrlImg::open()) at cell (6, 5)
		Image dis_open = DisabledImage(CtrlImg::open());
		w.DrawImage(6 * cell.cx, 5 * cell.cy, dis_open);
		const VTCell& c_dis = screen.At(6, 5);
		Check(c_dis.chr == 0x25A4 && c_dis.ink == SColorDisabled(),
		      "DisabledImage(CtrlImg::open) wrote glyph with SColorDisabled ink");

		// Draw CtrlsImg::O1 (checked checkbox) at cell (7, 5)
		w.DrawImage(7 * cell.cx, 5 * cell.cy, CtrlsImg::O1());
		const VTCell& c_chk = screen.At(7, 5);
		Check(c_chk.chr == 0x2611, "DrawImage(CtrlsImg::O1) wrote exact Unicode checkbox ☑ (0x2611)");

		// Draw CtrlsImg::S1 (selected radio) at cell (8, 5)
		w.DrawImage(8 * cell.cx, 5 * cell.cy, CtrlsImg::S1());
		const VTCell& c_rad = screen.At(8, 5);
		Check(c_rad.chr == 0x25CF, "DrawImage(CtrlsImg::S1) wrote exact Unicode radio ● (0x25CF)");

		// Draw CtrlsImg::SizeGrip at cell (9, 5)
		w.DrawImage(9 * cell.cx, 5 * cell.cy, CtrlsImg::SizeGrip());
		const VTCell& c_sg = screen.At(9, 5);
		Check(c_sg.chr == 0x25E2, "DrawImage(CtrlsImg::SizeGrip) wrote exact Unicode size grip ◢ (0x25E2)");

		gate_icon_draw = true;
	}

	// 4. ToolBar text-label style & button text mode
	{
		Check(ToolBar::StyleDefault().buttonkind == ToolButton::RIGHTLABEL,
		      "ToolBar default style uses ToolButton::RIGHTLABEL");
		Check(ToolBar::GetStdHeight() == cell.cy,
		      "ToolBar::GetStdHeight() returns single cell row height");

		TopWindow win;
		ToolBar tb;
		win.AddFrame(tb);
		tb.Set([&](Bar& bar) {
			bar.Add("Open", CtrlImg::open(), []{});
			bar.Add("Save", CtrlImg::save(), []{});

			// Add custom button with unregistered image + text
			ImageBuffer unreg_ib(16, 16);
			for(int y = 0; y < 16; y++)
				for(int x = 0; x < 16; x++)
					unreg_ib[y][x] = Magenta();
			bar.Add("Extra", Image(unreg_ib), []{});
		});
		win.Open();
		win.SetRect(0, 0, 80 * cell.cx, 24 * cell.cy);
		Ctrl::DoPaint();

		// Scan cells row 0 for "Open" and "Save"
		String row0;
		for(int x = 0; x < 60; x++) {
			dword ch = screen.At(x, 0).chr;
			if(ch >= 32 && ch < 128)
				row0.Cat((char)ch);
			else if(ch == 0x25A4)
				row0.Cat("[OPEN_ICON]");
			else if(ch == 0x25BC)
				row0.Cat("[SAVE_ICON]");
			else
				row0.Cat(' ');
		}

		Check(row0.Find("Open") >= 0, "ToolBar button displays label text 'Open'");
		Check(row0.Find("[OPEN_ICON]") >= 0, "ToolBar button displays registered icon glyph");
		Check(row0.Find("Save") >= 0, "ToolBar button displays label text 'Save'");
		Check(row0.Find("[SAVE_ICON]") >= 0, "ToolBar button displays registered save glyph");
		Check(row0.Find("Extra") >= 0, "ToolBar button with unregistered icon displays label text 'Extra'");

		win.Close();
		gate_toolbar_legible = true;
	}

	// 5. Terminal graphics protocol seam
	{
		TuiGraphics& g = TheTuiGraphics();
		Check(!g.CanDisplay(), "Default TuiGraphics driver is TuiGraphicsNull (CanDisplay == false)");
		Check(!g.Display(Rect(0, 0, 10, 5), CtrlImg::open()), "TuiGraphicsNull::Display returns false");

		// Test pluggable driver
		TestCustomGraphicsDriver test_driver;
		SetTuiGraphics(&test_driver);
		Check(TheTuiGraphics().CanDisplay(), "Pluggable TuiGraphics driver reports CanDisplay == true");
		Check(TheTuiGraphics().Display(Rect(0, 0, 10, 5), CtrlImg::open()), "Pluggable driver Display returns true");
		Check(test_driver.displayed, "Custom driver received display request");

		// Restore null driver
		SetTuiGraphics(nullptr);
		Check(!TheTuiGraphics().CanDisplay(), "Restored TuiGraphicsNull driver");

		gate_graphics_seam = true;
	}

	// 6. Overall gate_icons evaluation
	Check(gate_icon_registry && gate_nerd_fonts && gate_icon_draw &&
	      gate_toolbar_legible && gate_graphics_seam,
	      "All gate_icons sub-gates passed");

	Cout() << "\nALL CHECKS PASSED\n";
}
