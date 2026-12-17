#include <CtrlLib/CtrlLib.h>
#include <CtrlCore/TuiFontSys.h>
#include <CtrlCore/TuiDraw.h>
#include <CtrlCore/TuiRaster.h>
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

GUI_APP_MAIN
{
	StdLogSetup(LOG_COUT | LOG_FILE);
	TuiInitFontSys();
	TuiInitDraw();
	ChSysInit();

	Size cell = TuiCellSize();
	TuiScreen& screen = TheTuiScreen();
	screen.SetSize(Size(80, 25));

	// 1. Image downsampling & Block cache
	{
		ClearTuiBlockCache();
		ImageBuffer ib(16, 16);
		for(int y = 0; y < 16; y++) {
			for(int x = 0; x < 16; x++) {
				if(x < 8 && y < 8)       ib[y][x] = Red();
				else if(x >= 8 && y < 8)  ib[y][x] = Green();
				else if(x < 8 && y >= 8)  ib[y][x] = Blue();
				else                      ib[y][x] = Yellow();
			}
		}
		Image img = ib;

		SystemDraw w;
		// First draw: cache miss
		w.DrawImage(0, 0, 16, 16, img);
		Check(GetTuiBlockCacheMisses() == 1, "First image draw registers a cache miss");
		Check(GetTuiBlockCacheHits() == 0, "Cache hits is 0 before repeat");

		// Second draw of identical image: cache hit
		w.DrawImage(0, 0, 16, 16, img);
		Check(GetTuiBlockCacheHits() == 1, "Second image draw of identical image hits cache");

		// Verify that cells were actually written
		const VTCell& c0 = screen.At(0, 0);
		Check(c0.chr != 0 || !IsNull(c0.paper), "Image rasterisation wrote valid cells");
	}

	// 2. Diagonal line rasterisation (DrawLineOp)
	{
		SystemDraw w;
		w.DrawLine(0, 0, 40, 32, 2, Red());
		bool found = false;
		for(int cy = 0; cy <= 3; cy++)
			for(int cx = 0; cx <= 5; cx++) {
				const VTCell& c = screen.At(cx, cy);
				if(c.chr != 0 || !IsNull(c.paper))
					found = true;
			}
		Check(found, "Diagonal line rasterised into cells without error");
	}

	// 3. Ellipse & Arc rasterisation
	{
		SystemDraw w;
		w.DrawEllipse(Rect(16, 16, 48, 48), Green(), 2, Blue());
		w.DrawArc(Rect(32, 16, 64, 48), Point(32, 32), Point(64, 32), 2, Yellow());
		bool found = false;
		for(int cy = 1; cy <= 4; cy++)
			for(int cx = 2; cx <= 8; cx++) {
				const VTCell& c = screen.At(cx, cy);
				if(c.chr != 0 || !IsNull(c.paper))
					found = true;
			}
		Check(found, "Ellipse and Arc rasterised into cells without error");
	}

	// 4. Polygon rasterisation (DrawPolyPolyPolygonOp & DrawPolyPolylineOp)
	{
		SystemDraw w;
		Point poly[3] = { Point(80, 20), Point(120, 60), Point(40, 60) };
		w.DrawPolygon(poly, 3, Cyan(), 1, White());
		w.DrawPolyline(poly, 3, 2, Magenta());
		bool found = false;
		for(int cy = 1; cy <= 5; cy++)
			for(int cx = 5; cx <= 16; cx++) {
				const VTCell& c = screen.At(cx, cy);
				if(c.chr != 0 || !IsNull(c.paper))
					found = true;
			}
		Check(found, "Polygon and polyline rasterised into cells without error");
	}

	// 5. Drawing playback (DrawDrawingOp)
	{
		DrawingDraw dw(80, 80);
		dw.DrawRect(0, 0, 80, 80, White());
		dw.DrawLine(0, 0, 80, 80, 3, Red());
		Drawing d = dw.GetResult();

		SystemDraw w;
		w.DrawDrawing(Rect(0, 64, 80, 144), d);
		bool found = false;
		for(int cy = 4; cy <= 10; cy++)
			for(int cx = 0; cx <= 10; cx++) {
				const VTCell& c = screen.At(cx, cy);
				if(c.chr != 0 || !IsNull(c.paper))
					found = true;
			}
		Check(found, "Drawing object playback rasterised without error");
	}

	// 6. Oversized styled text (TUI_FONT_RASTER & 8x8 block alphabet)
	{
		Font big_font(Font::STDFONT, cell.cy * 2);
		Check(ClassifyTuiFont(big_font) == TUI_FONT_RASTER, "2x cell height font classifies as TUI_FONT_RASTER");

		SystemDraw w;
		w.DrawText(0, 160, "TUI", big_font, White());
		const VTCell& c = screen.At(0, 10);
		Check(c.chr != 0 || !IsNull(c.paper), "Oversized raster text rendered onto screen");
	}

	// 7. Sub-cell resolution ladder (L0, L1, L2, L3, Braille)
	{
		ImageBuffer ib(16, 16);
		for(int y = 0; y < 16; y++)
			for(int x = 0; x < 16; x++)
				ib[y][x] = ((x / 4) + (y / 4)) % 2 == 0 ? White() : Black();
		Image checker = ib;

		// L0: 1x1 flat cells
		SetTuiBlockMode(TUI_BLOCKS_L0);
		Check(GetTuiBlockMode() == TUI_BLOCKS_L0, "Block mode set to L0");
		VTCell cell_L0;
		bool ok0 = TuiSampleCell(checker, Rect(checker.GetSize()), Rect(0, 0, cell.cx, cell.cy),
		                         Rect(0, 0, cell.cx, cell.cy), Null, TUI_BLOCKS_L0, Black(), cell_L0);
		Check(ok0 && cell_L0.chr == ' ', "L0 mode emits space with flat paper fill");

		// L1: 2x1 half blocks
		ImageBuffer ib_tb(16, 16);
		for(int y = 0; y < 16; y++)
			for(int x = 0; x < 16; x++)
				ib_tb[y][x] = (y < 8) ? White() : Black();
		Image top_bottom = ib_tb;

		SetTuiBlockMode(TUI_BLOCKS_L1);
		VTCell cell_L1;
		bool ok1 = TuiSampleCell(top_bottom, Rect(top_bottom.GetSize()), Rect(0, 0, cell.cx, cell.cy),
		                         Rect(0, 0, cell.cx, cell.cy), Null, TUI_BLOCKS_L1, Black(), cell_L1);
		Check(ok1 && cell_L1.chr == 0x2580, "L1 mode emits half block 0x2580");

		// L2: 2x2 quadrants (top-left white, others black)
		ImageBuffer ib_quad(16, 16);
		for(int y = 0; y < 16; y++)
			for(int x = 0; x < 16; x++)
				ib_quad[y][x] = (x < 8 && y < 8) ? White() : Black();
		Image quad_img = ib_quad;

		SetTuiBlockMode(TUI_BLOCKS_L2);
		VTCell cell_L2;
		bool ok2 = TuiSampleCell(quad_img, Rect(quad_img.GetSize()), Rect(0, 0, cell.cx, cell.cy),
		                         Rect(0, 0, cell.cx, cell.cy), Null, TUI_BLOCKS_L2, Black(), cell_L2);
		Check(ok2 && cell_L2.chr == 0x2598, "L2 mode emits Unicode quadrant upper-left block 0x2598");

		// Braille: 2x4 monochrome dots (dot 1 white, others black)
		ImageBuffer ib_dot(16, 16);
		for(int y = 0; y < 16; y++)
			for(int x = 0; x < 16; x++)
				ib_dot[y][x] = (x < 4 && y < 4) ? White() : Black();
		Image dot_img = ib_dot;

		SetTuiBlockMode(TUI_BLOCKS_BRAILLE);
		VTCell cell_br;
		bool ok_br = TuiSampleCell(dot_img, Rect(dot_img.GetSize()), Rect(0, 0, cell.cx, cell.cy),
		                           Rect(0, 0, cell.cx, cell.cy), Null, TUI_BLOCKS_BRAILLE, Black(), cell_br);
		Check(ok_br && cell_br.chr == 0x2801, "Braille mode emits Unicode braille dot 1 (0x2801)");

		// L3: 2x3 sextants (dot 1 white, others black)
		SetTuiBlockMode(TUI_BLOCKS_L3);
		VTCell cell_L3;
		bool ok3 = TuiSampleCell(dot_img, Rect(dot_img.GetSize()), Rect(0, 0, cell.cx, cell.cy),
		                         Rect(0, 0, cell.cx, cell.cy), Null, TUI_BLOCKS_L3, Black(), cell_L3);
		Check(ok3 && cell_L3.chr == 0x1FB00, "L3 mode emits Unicode sextant-1 (0x1FB00)");

		// Reset to default L2
		SetTuiBlockMode(TUI_BLOCKS_L2);
	}

	// 8. Error-graphics audit across the entire screen
	{
		Size sz = screen.GetSize();
		int error_count = 0;
		for(int y = 0; y < sz.cy; y++) {
			for(int x = 0; x < sz.cx; x++) {
				const VTCell& c = screen.At(x, y);
				if(c.chr == '?' && c.paper == Magenta())
					error_count++;
			}
		}
		Check(error_count == 0, "Zero error graphics cells ('?' on magenta) across entire screen");
	}

	Cout() << "\nALL CHECKS PASSED\n";
}
