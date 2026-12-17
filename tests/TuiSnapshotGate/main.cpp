#include <CtrlLib/CtrlLib.h>
#include <CtrlCore/TuiTermHeadless.h>
#include <CtrlCore/TuiDraw.h>
using namespace Upp;
static int sPassCount = 0, sFailCount = 0;
static bool sWriteText = false;
// Text baselines are local; attribute baselines come from the pinned source.
static String sGoldenDir = "tests/TuiSnapshotGate/goldens";
static String sCaptureDir;
void Check(bool ok, const char *description) {
 Cout() << (ok ? "OK   " : "FAIL ") << description << "\n";
 if(ok) sPassCount++; else sFailCount++;
}
bool CheckGolden(const String& name, const String& actual_text, const String& actual_attrs) {
 String text = AppendFileName(sGoldenDir, name + ".txt");
 String attrs = AppendFileName(sGoldenDir, name + ".attrs");
 if(!sCaptureDir.IsEmpty()) {
  if(!SaveFile(AppendFileName(sCaptureDir, name + ".txt"), actual_text) ||
     !SaveFile(AppendFileName(sCaptureDir, name + ".attrs"), actual_attrs)) {
   Cout() << "FAIL cannot capture " << name << "\n"; sFailCount++; return false;
  }
 }
 if(sWriteText && !FileExists(text)) {
  if(!SaveFile(text, actual_text)) { Cout() << "FAIL cannot write " << text << "\n"; sFailCount++; return false; }
  Cout() << "TEXT BASELINE " << text << "\n";
 }
 bool ok = true;
 if(!FileExists(text) || !FileExists(attrs)) { Cout() << "FAIL missing golden " << name << "\n"; ok = false; }
 else {
  if(LoadFile(text) != actual_text) { Cout() << "FAIL text " << name << "\n"; ok = false; }
  if(LoadFile(attrs) != actual_attrs) { Cout() << "FAIL attrs " << name << "\n"; ok = false; }
 }
 if(ok) { Cout() << "OK   " << name << "\n"; sPassCount++; }
 else sFailCount++;
 return ok;
}

GUI_APP_MAIN
{
	const Vector<String>& args = CommandLine();
	for(const String& a : args) {
		if(a == "--write-text-baseline")
			sWriteText = true;
		else if(a.StartsWith("--goldens="))
			sGoldenDir = a.Mid(10);
		else if(a.StartsWith("--capture-dir="))
			sCaptureDir = a.Mid(14);
	}

	Cout() << "=== TuiSnapshotGate: Phase 13 Verification ===\n";
	Cout() << "Mode: " << (sWriteText ? "WRITE MISSING TEXT BASELINES" : "COMPARE AGAINST GOLDENS") << "\n\n";

	// Configure headless terminal harness
	TuiTerminalHeadless& term = GetTuiTerminalHeadless();
	SetTuiTerminalOverride(&term);
	TheTuiTerminal().Start();
	term.SetSize(Size(80, 25));

	// -----------------------------------------------------------------------
	// 1. Layout, Text, and Clipping
	// -----------------------------------------------------------------------
	Cout() << "--- 1. Layout, Text and Clipping ---\n";
	{
		TopWindow win;
		win.SetRect(0, 0, 80 * 8, 25 * 16);

		Label lblNormal;
		lblNormal.SetText("Unclipped Label Text");
		win.Add(lblNormal.LeftPos(16, 200).TopPos(32, 16)); // (2, 2) cells

		ParentCtrl boxNarrow;
		Label lblClipped;
		lblClipped.SetText("Very Long Label That Will Be Truncated");
		boxNarrow.Add(lblClipped.LeftPos(0, 300).TopPos(0, 16));
		win.Add(boxNarrow.LeftPos(16, 80).TopPos(64, 16)); // 10 cells wide (80 px)

		win.Open();
		Ctrl::ProcessEvents();

		Check(Zx(100) > 0, "Zx(100) > 0");
		Check(Zy(100) > 0, "Zy(100) > 0");
		Check(Ctrl::LayoutZoom(100, 100) == Size(Zx(100), Zy(100)), "Ctrl::LayoutZoom(100, 100) matches Size(Zx(100), Zy(100))");

		// Check unclipped label text in cell screen
		String row2;
		for(int x = 2; x < 22; x++)
			row2.Cat((char)TheTuiScreen().At(x, 2).chr);
		Check(row2 == "Unclipped Label Text", "Label string appears at cell (2, 2) unclipped");

		// Check clipped label: cells beyond width 10 must not spill into parent
		VTCell outside = TheTuiScreen().At(13, 4); // row 4, col 13 (outside box of 2..11)
		Check(outside.chr == ' ' || outside.chr == 0, "Label wider than parent is cleanly clipped per cell");

		CheckGolden("snapshot_layout_text", term.DumpText(), term.DumpAttrs());
		win.Close();
		Ctrl::ProcessEvents();
	}

	// -----------------------------------------------------------------------
	// 2. Borders & Themes
	// -----------------------------------------------------------------------
	Cout() << "\n--- 2. Borders and Themes ---\n";
	{
		TopWindow win;
		win.SetRect(0, 0, 60 * 8, 15 * 16);

		Label lbl;
		lbl.SetText("Theme Demonstration Screen");
		Button btn;
		btn.SetLabel("Action");
		win.Add(lbl.LeftPos(16, 250).TopPos(32, 16));
		win.Add(btn.LeftPos(16, 120).TopPos(64, 24));
		win.Open();

		// Border policy tests
		ChBorderPolicyValue_Write(CHBORDER_NONE);
		Check(ChBorderPolicyValue() == CHBORDER_NONE, "Border policy set to NONE");
		ChBorderPolicyValue_Write(CHBORDER_GRAPHIC);
		Check(ChBorderPolicyValue() == CHBORDER_GRAPHIC, "Border policy set to GRAPHIC");
		ChBorderPolicyValue_Write(CHBORDER_PAPER);
		Check(ChBorderPolicyValue() == CHBORDER_PAPER, "Border policy set to PAPER");

		// Dark skin
		ChTuiDarkSkin();
		ChInvalidate();
		Ctrl::ProcessEvents();
		String dark_text = term.DumpText();
		String dark_attrs = term.DumpAttrs();
		CheckGolden("snapshot_theme_dark", dark_text, dark_attrs);

		// Light skin
		ChTuiLightSkin();
		ChInvalidate();
		Ctrl::ProcessEvents();
		String light_text = term.DumpText();
		String light_attrs = term.DumpAttrs();
		CheckGolden("snapshot_theme_light", light_text, light_attrs);

		Check(dark_text == light_text, "Dark and light themes produce identical text dumps");
		Check(dark_attrs != light_attrs, "Dark and light themes produce distinct attribute dumps");

		// Restore Dark skin
		ChTuiDarkSkin();
		ChInvalidate();
		win.Close();
		Ctrl::ProcessEvents();
	}

	// -----------------------------------------------------------------------
	// 3. Color Depth Quantization
	// -----------------------------------------------------------------------
	Cout() << "\n--- 3. Color Depth Quantization ---\n";
	{
		TopWindow win;
		win.SetRect(0, 0, 50 * 8, 10 * 16);
		Label lbl;
		lbl.SetText("Color Quantization Probe");
		win.Add(lbl.LeftPos(8, 200).TopPos(16, 16));
		win.Open();

		TuiCapabilities caps = term.GetCapabilities();

		// 24-bit TrueColor
		caps.colors = 1 << 24;
		term.SetCapabilities(caps);
		TheTuiScreen().SetColorPolicy(TuiScreen::COLOR_RGB);
		Ctrl::ProcessEvents();
		CheckGolden("snapshot_color_24bit", term.DumpText(), term.DumpAttrs());

		// 256-color
		caps.colors = 256;
		term.SetCapabilities(caps);
		Ctrl::ProcessEvents();
		CheckGolden("snapshot_color_256", term.DumpText(), term.DumpAttrs());

		// 16-color ANSI
		caps.colors = 16;
		term.SetCapabilities(caps);
		TheTuiScreen().SetColorPolicy(TuiScreen::COLOR_ANSI16);
		Ctrl::ProcessEvents();
		CheckGolden("snapshot_color_16", term.DumpText(), term.DumpAttrs());

		// Invariant: no adjacent primary colors collapse at 16
		int r = NearestAnsi16(Color(255, 0, 0));
		int g = NearestAnsi16(Color(0, 255, 0));
		int b = NearestAnsi16(Color(0, 0, 255));
		Check(r != g && g != b && r != b, "No two primary colors collapse into same slot at 16-colors");

		// Restore TrueColor
		caps.colors = 1 << 24;
		term.SetCapabilities(caps);
		TheTuiScreen().SetColorPolicy(TuiScreen::COLOR_RGB);
		win.Close();
		Ctrl::ProcessEvents();
	}

	// -----------------------------------------------------------------------
	// 7. Wide Characters (CJK)
	// -----------------------------------------------------------------------
	Cout() << "\n--- 7. Wide Characters (CJK) ---\n";
	{
		TopWindow win;
		win.SetRect(0, 0, 60 * 8, 10 * 16);

		Label lbl;
		lbl.SetText("CJK: 漢字測試 (End)");
		win.Add(lbl.LeftPos(8, 300).TopPos(16, 16));
		win.Open();
		Ctrl::ProcessEvents();

		// Verify 2-cell width
		VTCell kanji1 = TheTuiScreen().At(6, 1);
		VTCell kanji1_cont = TheTuiScreen().At(7, 1);
		Check(kanji1.GetWidth() == 2, "CJK character reports width == 2 cells");
		Check(kanji1_cont.chr == 1, "CJK continuation cell carries chr == 1");

		CheckGolden("snapshot_wide_chars", term.DumpText(), term.DumpAttrs());

		win.Close();
		Ctrl::ProcessEvents();
	}

	// -----------------------------------------------------------------------
	// 8. Block Graphics
	// -----------------------------------------------------------------------
	Cout() << "\n--- 8. Sub-Cell Block Graphics ---\n";
	{
		struct CustomBoxCtrl : public Ctrl {
			void Paint(Draw& w) override {
				w.DrawRect(GetSize(), SColorFace());
				w.DrawLine(2, 2, 40, 20, 2, SColorHighlight());
				w.DrawRect(10, 10, 20, 10, LtRed());
			}
		};

		TopWindow win;
		win.SetRect(0, 0, 40 * 8, 15 * 16);
		CustomBoxCtrl box;
		win.Add(box.SizePos());
		win.Open();

		SetTuiBlockMode(TUI_BLOCKS_L2);
		Ctrl::ProcessEvents();
		CheckGolden("snapshot_graphics_l2", term.DumpText(), term.DumpAttrs());

		SetTuiBlockMode(TUI_BLOCKS_BRAILLE);
		Ctrl::ProcessEvents();
		CheckGolden("snapshot_graphics_braille", term.DumpText(), term.DumpAttrs());

		SetTuiBlockMode(TUI_BLOCKS_L2);
		win.Close();
		Ctrl::ProcessEvents();
	}

	// -----------------------------------------------------------------------
	// 9. Popups and Menus
	// -----------------------------------------------------------------------
	Cout() << "\n--- 9. Popups and Menus ---\n";
	{
		TopWindow win;
		win.SetRect(0, 0, 60 * 8, 15 * 16);
		MenuBar menu;
		menu.Set([&](Bar& bar) {
			bar.Sub("File", [&](Bar& sub) {
				sub.Add("New", [] {});
				sub.Add("Open", [] {});
				sub.Add("Exit", [] {});
			});
			bar.Sub("Help", [&](Bar& sub) {
				sub.Add("About", [] {});
			});
		});
		win.AddFrame(menu);
		win.Open();
		Ctrl::ProcessEvents();

		CheckGolden("snapshot_menu_closed", term.DumpText(), term.DumpAttrs());

		// Open File menu via F10 then Enter
		term.FeedKeys("\x1b[21~"); // F10 menu bar focus
		term.FeedKeys("\r");       // Open first menu
		Ctrl::ProcessEvents();

		CheckGolden("snapshot_menu_open", term.DumpText(), term.DumpAttrs());

		// Close menu with Escape
		term.FeedKeys("\x1b");
		Ctrl::ProcessEvents();

		win.Close();
		Ctrl::ProcessEvents();
	}

	TheTuiTerminal().Stop();
	SetTuiTerminalOverride(nullptr);
	Cout() << Format("Rendering checks: %d passed, %d failed\n", sPassCount, sFailCount);
	if(sFailCount) SetExitCode(1);
}
