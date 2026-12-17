#include <CtrlLib/CtrlLib.h>
#include <CtrlCore/TuiFontSys.h>
#include <CtrlCore/TuiDraw.h>
#include <CtrlCore/TuiScreen.h>
#include <CtrlCore/TuiTerminal.h>
#include <CtrlCore/TuiLook.h>

using namespace Upp;

// Mock terminal for capturing VT output
struct MemTerminal : public TuiTerminal {
	TuiCapabilities caps;
	String out;

	MemTerminal() {
		caps.colors = 16;
	}

	bool Start() override { return true; }
	void Stop() override {}
	const TuiCapabilities& GetCapabilities() const override { return caps; }
	Size GetCellSize() override { return Size(8, 16); }
	void Put(const String& bytes) override { out.Cat(bytes); }
	void Sync() override {}
	void SetCursor(Point cell, bool visible) override {}
	bool WaitInput(int ms) override { return false; }
	String ReadInput() override { return String(); }
	void WakeUp() override {}
};

void Check(bool cond, const char *msg)
{
	if(!cond) {
		Cerr() << "FAILED: " << msg << "\n";
		Panic(msg);
	}
	Cout() << "OK   " << msg << "\n";
}

int main(int argc, const char *argv[])
{
	StdLogSetup(LOG_COUT | LOG_FILE);
	TuiInitFontSys();
	TuiInitDraw();
	ChSysInit();

	Size cell = TuiCellSize();
	TuiScreen& screen = TheTuiScreen();
	screen.SetSize(Size(20, 10));

	// 1. Initial dark skin & font attributes
	Check(IsDark(SColorPaper()), "initial theme defaults to dark");
	Check(ChAttrHeader() == CHATR_BOLD, "ChAttrHeader defaults to bold");
	Check(ChAttrDisabled() == CHATR_FAINT, "ChAttrDisabled defaults to faint");
	Check(ChAttrAccessKey() == CHATR_UNDERLINE, "ChAttrAccessKey defaults to underline");
	Check(ChAttrLink() == CHATR_UNDERLINE, "ChAttrLink defaults to underline");
	Check(ChAttrTitle() == CHATR_BOLD, "ChAttrTitle defaults to bold");
	Check(WithAttr(StdFont(), ChAttrHeader()).IsBold(), "WithAttr helper applies bold attribute");

	// 2. Border policies and margins
	ChBorderPolicyValue_Write(CHBORDER_NONE);
	Check(ChMargins(Color(Black())) == Rect(0, 0, 0, 0), "CHBORDER_NONE: Color look has zero margins");
	Check(ChMargins(ChBorder(NULL, Black())) == Rect(0, 0, 0, 0), "CHBORDER_NONE: ChBorder look has zero margins");

	ChBorderPolicyValue_Write(CHBORDER_GRAPHIC);
	Check(ChMargins(Color(Black())) == Rect(cell.cx, cell.cy, cell.cx, cell.cy), "CHBORDER_GRAPHIC: Color look has 1-cell margins");
	Check(ChMargins(ChBorder(NULL, Black())) == Rect(cell.cx, cell.cy, cell.cx, cell.cy), "CHBORDER_GRAPHIC: ChBorder look has 1-cell margins");

	// 3. Composite look type inspection
	Value b = ChBorder(NULL, SColorFace());
	Check(IsType<ChBorderData>(b), "ChBorder produces IsType<ChBorderData>");
	Check(IsType<sChBorder>(b), "ChBorder maintains sChBorder typedef compatibility");

	Value lw = ChLookWith(SColorFace(), Image());
	Check(IsType<ChLookWithData>(lw), "ChLookWith produces IsType<ChLookWithData>");
	Check(IsType<sChLookWith>(lw), "ChLookWith maintains sChLookWith typedef compatibility");

	// 4. Box border glyph rendering
	{
		SystemDraw w;
		w.Clip(Rect(0, 0, 20 * cell.cx, 10 * cell.cy));
		TuiPaintBoxBorder(w, Rect(0, 0, 10 * cell.cx, 5 * cell.cy), White());
		w.End();

		Check(screen.At(0, 0).chr == 0x250C, "box border top-left corner is 0x250C (┌)");
		Check(screen.At(9, 0).chr == 0x2510, "box border top-right corner is 0x2510 (┐)");
		Check(screen.At(0, 4).chr == 0x2514, "box border bottom-left corner is 0x2514 (└)");
		Check(screen.At(9, 4).chr == 0x2518, "box border bottom-right corner is 0x2518 (┘)");
		Check(screen.At(1, 0).chr == 0x2500, "box border top edge is 0x2500 (─)");
		Check(screen.At(0, 1).chr == 0x2502, "box border left edge is 0x2502 (│)");
	}

	// 5. Skin switching: light skin
	ChTuiLightSkin();
	Check(!IsDark(SColorPaper()), "ChTuiLightSkin sets light SColorPaper");
	Check(SColorText().Resolved() == Black(), "ChTuiLightSkin sets black text");
	Check(screen.GetColorPolicy() == TuiScreen::COLOR_RGB, "ChTuiLightSkin sets COLOR_RGB policy");

	// 6. Skin switching: ANSI-16 skin
	ChTuiAnsi16Skin();
	Check(screen.GetColorPolicy() == TuiScreen::COLOR_ANSI16, "ChTuiAnsi16Skin sets COLOR_ANSI16 policy");
	Check(SColorPaper().GetSpecial() == 0, "ChTuiAnsi16Skin sets SColorPaper to Special(0)");
	Check(SColorText().GetSpecial() == 7, "ChTuiAnsi16Skin sets SColorText to Special(7)");
	Check(SColorHighlight().GetSpecial() == 4, "ChTuiAnsi16Skin sets SColorHighlight to Special(4)");
	Check(SColorHighlightText().GetSpecial() == 15, "ChTuiAnsi16Skin sets SColorHighlightText to Special(15)");
	Check(SColorDisabled().GetSpecial() == 8, "ChTuiAnsi16Skin sets SColorDisabled to Special(8)");

	// 7. Direct ANSI 16 emission check
	{
		MemTerminal term;
		screen.Invalidate();
		screen.Fill(Rect(0, 0, 20, 10), VTCell());
		VTCell& c = screen.At(0, 0);
		c.chr = 'Z';
		c.ink = Color::Special(12); // Bright Blue -> 94
		c.paper = Color::Special(0); // Black -> 40
		screen.Flush(term);
		Check(term.out.Find("94") >= 0, "EmitColor emits ANSI 94 for Color::Special(12)");
		Check(term.out.Find("40") >= 0, "EmitColor emits ANSI 40 for Color::Special(0)");
	}

	// 8. Theme detection logic
	SetEnv("UPP_TUI_THEME", "dark");
	Check(IsSystemThemeDark(), "IsSystemThemeDark honors UPP_TUI_THEME=dark");
	SetEnv("UPP_TUI_THEME", "light");
	Check(!IsSystemThemeDark(), "IsSystemThemeDark honors UPP_TUI_THEME=light");
	SetEnv("UPP_TUI_THEME", "");

	// 9. GetAllChSkins registration
	auto skins = GetAllChSkins();
	Check(skins.GetCount() >= 4, "GetAllChSkins lists at least 4 skins");
	bool foundHost = false, foundDark = false, foundLight = false, foundAnsi16 = false;
	for(const auto& sk : skins) {
		if(sk.b == "Host platform") foundHost = true;
		if(sk.b == "TUI Dark") foundDark = true;
		if(sk.b == "TUI Light") foundLight = true;
		if(sk.b == "TUI ANSI 16") foundAnsi16 = true;
	}
	Check(foundHost && foundDark && foundLight && foundAnsi16, "GetAllChSkins contains all TUI skins");

	// Reset back to Dark skin as standard default
	ChTuiDarkSkin();
	Check(IsDark(SColorPaper()), "reset back to ChTuiDarkSkin succeeds");

	Cout() << "\nALL CHECKS PASSED\n";
	return 0;
}
