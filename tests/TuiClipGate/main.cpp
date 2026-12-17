#include <CtrlLib/CtrlLib.h>
#include <CtrlCore/TuiFontSys.h>
#include <CtrlCore/TuiDraw.h>
#include <CtrlCore/TuiScreen.h>
#include <CtrlCore/TuiTerminal.h>
#include <CtrlCore/TuiLook.h>
#include <CtrlCore/TuiClip.h>
#include <CtrlCore/TuiKbd.h>

using namespace Upp;

void Check(bool cond, const char *msg)
{
	if(!cond) {
		Cerr() << "FAILED: " << msg << "\n";
		Panic(msg);
	}
	Cout() << "OK   " << msg << "\n";
}

struct DnDTestTarget : Ctrl {
	bool   hover = false;
	bool   dropped = false;
	String dropped_text;

	void DragAndDrop(Point p, PasteClip& clip) override
	{
		if(AcceptText(clip)) {
			dropped = true;
			dropped_text = GetString(clip);
			clip.SetAction(DND_COPY);
		}
		else if(clip.IsAvailable("text")) {
			hover = true;
			clip.SetAction(DND_COPY);
		}
	}

	void DragLeave() override
	{
		hover = false;
	}
};

struct DnDTestSource : Ctrl {
	int result_action = DND_NONE;

	void StartDrag(const String& text)
	{
		VectorMap<String, ClipData> data;
		data.Add("text", ClipData(text));
		result_action = DoDragAndDrop("text", Image(), DND_COPY | DND_MOVE, data);
	}
};

GUI_APP_MAIN
{
	StdLogSetup(LOG_COUT | LOG_FILE);
	TuiInitFontSys();
	TuiInitDraw();
	ChSysInit();

	TheTuiScreen().SetSize(Size(80, 24));

	// ------------------------------------------------------------------------
	// 1. Internal Clipboard (Tier 1) and PasteClip truthful reporting
	// ------------------------------------------------------------------------
	{
		ClearClipboard();
		Check(!IsClipboardAvailableText(), "Initial clipboard has no text");
		Check(!IsClipboardAvailableImage(), "Initial clipboard has no image");
		Check(!IsClipboardAvailable("custom_type"), "Initial clipboard has no custom_type");

		// PasteClip before write
		PasteClip emptyClip = Ctrl::Clipboard();
		Check(!emptyClip.IsAvailable("text"), "PasteClip reports text unavailable when empty");
		Check(!emptyClip.IsAvailable("image"), "PasteClip reports image unavailable when empty");
		Check(!emptyClip.IsAvailable("files"), "PasteClip reports files unavailable when empty");

		// Write text
		AppendClipboardText("TUI Clipboard Content");
		Check(IsClipboardAvailableText(), "Clipboard text is available after write");
		Check(ReadClipboardText() == "TUI Clipboard Content", "ReadClipboardText returns written text");
		Check(ReadClipboardUnicodeText() == WString("TUI Clipboard Content"), "ReadClipboardUnicodeText returns written text");

		PasteClip textClip = Ctrl::Clipboard();
		Check(textClip.IsAvailable("text"), "PasteClip reports text available");
		Check(!textClip.IsAvailable("image"), "PasteClip reports image unavailable when only text exists");
		Check(!textClip.IsAvailable("files"), "PasteClip reports files unavailable when only text exists");
		Check(AcceptText(textClip), "AcceptText succeeds for text clip");
		Check(GetString(textClip) == "TUI Clipboard Content", "GetString returns matching text");

		// Write image
		Image img = CreateImage(Size(12, 12), Blue());
		AppendClipboardImage(img);
		Check(IsClipboardAvailableImage(), "Clipboard image is available after write");
		Image rimg = ReadClipboardImage();
		Check(rimg.GetSize() == Size(12, 12), "ReadClipboardImage returns valid image");

		PasteClip imgClip = Ctrl::Clipboard();
		Check(imgClip.IsAvailable("image"), "PasteClip reports image available");
		Check(AcceptImage(imgClip), "AcceptImage succeeds for image clip");

		// Write custom format
		AppendClipboard("custom_payload", "binary_data_test_123");
		Check(IsClipboardAvailable("custom_payload"), "Custom format is available in clipboard");
		Check(ReadClipboard("custom_payload") == "binary_data_test_123", "ReadClipboard returns custom format data");

		// Clear clipboard
		ClearClipboard();
		Check(!IsClipboardAvailableText(), "Clipboard cleared: text removed");
		Check(!IsClipboardAvailableImage(), "Clipboard cleared: image removed");
		Check(!IsClipboardAvailable("custom_payload"), "Clipboard cleared: custom format removed");
	}

	// ------------------------------------------------------------------------
	// 2. POSIX OSC 52 Write and Truncation Limit (Tier 3)
	// ------------------------------------------------------------------------
	{
		ClearTuiOsc52Stats();
		Check(GetTuiOsc52WriteCount() == 0, "Initial OSC 52 write count is 0");
		Check(GetTuiOsc52TruncatedCount() == 0, "Initial OSC 52 truncated count is 0");

		TuiWriteOsc52("Standard length text");
		Check(GetTuiOsc52WriteCount() == 1, "OSC 52 write count incremented on normal write");
		Check(GetTuiOsc52TruncatedCount() == 0, "No truncation on normal write (< 75KB)");

		// Large payload test (> 75 KB payload limit)
		String largePayload('Z', 100 * 1024);
		TuiWriteOsc52(largePayload);
		Check(GetTuiOsc52WriteCount() == 2, "OSC 52 write count incremented on large write");
		Check(GetTuiOsc52TruncatedCount() == 1, "OSC 52 truncated count incremented for > 75KB payload");

		// OSC 52 suppression during internal operations
		TuiSuppressOsc52(true);
		AppendClipboardText("Suppressed clipboard text");
		Check(GetTuiOsc52WriteCount() == 2, "OSC 52 write was suppressed when suppression flag is set");

		TuiSuppressOsc52(false);
		AppendClipboardText("Unsuppressed clipboard text");
		Check(GetTuiOsc52WriteCount() == 3, "OSC 52 write resumed when suppression flag is cleared");
	}

	// ------------------------------------------------------------------------
	// 3. OSC 52 Read Capability and Terminal Response Parsing
	// ------------------------------------------------------------------------
	{
		SetTuiOsc52ReadMode(0);
		Check(!IsTuiOsc52ReadEnabled(), "OSC 52 read capability disabled in mode 0");

		SetTuiOsc52ReadMode(1);
		Check(IsTuiOsc52ReadEnabled(), "OSC 52 read capability enabled in mode 1");

		// Feed simulated OSC 52 response from terminal: "OSC 52 ; c ; <base64> BEL"
		// Base64 of "Remote System Clip" is "UmVtb3RlIFN5c3RlbSBDbGlw"
		TuiFeedInput("\033]52;c;UmVtb3RlIFN5c3RlbSBDbGlw\007");

		String readResult = TuiReadOsc52(10);
		Check(readResult == "Remote System Clip", "TuiReadOsc52 decoded remote terminal clipboard response");

		// When OSC 52 read is enabled, ReadClipboardText() accesses terminal clipboard
		TuiFeedInput("\033]52;c;UmVtb3RlIFN5c3RlbSBDbGlw\007");
		Check(ReadClipboardText() == "Remote System Clip", "ReadClipboardText accesses OSC 52 response");

		// Reset read capability
		SetTuiOsc52ReadMode(0);
		Check(!IsTuiOsc52ReadEnabled(), "OSC 52 read mode reset to disabled");
	}

	// ------------------------------------------------------------------------
	// 4. Bracketed Paste and File Drop Heuristic
	// ------------------------------------------------------------------------
	{
		// Regular bracketed paste without file drop heuristic
		SetTuiPasteFileDropEnabled(false);
		TuiFeedInput("\033[200~Normal bracketed paste\033[201~");
		Check(ReadClipboardText() == "Normal bracketed paste", "Bracketed paste populates internal clipboard");

		PasteClip clip1 = Ctrl::Clipboard();
		Check(!clip1.IsAvailable("files"), "Files format unavailable for regular paste");

		// File drop heuristic enabled
		SetTuiPasteFileDropEnabled(true);
		String repoFile = "/yhteinen/active/sblo/Dev/ai-upp/reference/TuiClipGate/AGENTS.md";
		TuiFeedInput("\033[200~" + repoFile + "\033[201~");

		PasteClip clip2 = Ctrl::Clipboard();
		Check(clip2.IsAvailable("files"), "Files format available when dropped path exists");
		Vector<String> files = GetFiles(clip2);
		Check(files.GetCount() == 1 && files[0] == repoFile, "GetFiles returns dropped file path");

		SetTuiPasteFileDropEnabled(false);
	}

	// ------------------------------------------------------------------------
	// 5. Intra-App Drag and Drop (TuiDnDLoop : LocalLoop)
	// ------------------------------------------------------------------------
	{
		TopWindow win;
		DnDTestSource src;
		DnDTestTarget dst;

		// Place source on left (cols 0..39), target on right (cols 40..79)
		Size cell = TuiCellSize();
		win.Add(src.LeftPos(0, 40 * cell.cx).TopPos(0, 20 * cell.cy));
		win.Add(dst.LeftPos(40 * cell.cx, 40 * cell.cx).TopPos(0, 20 * cell.cy));
		win.Open();
		Ctrl::ProcessEvents();

		// Inter-app drag refusal: external PasteClip without active DnD loop
		{
			ClearClipboard();
			PasteClip extClip;
			Check(!extClip.IsAvailable("text"), "Non-DnD empty PasteClip reports text unavailable");
			dst.DragAndDrop(Point(5, 5), extClip);
			Check(!dst.dropped, "External drop without clipboard data is rejected cleanly");
		}

		// Test 5a: Drag cancelled via Escape key
		{
			dst.dropped = false;
			dst.hover = false;

			// Schedule Escape key to cancel drag while LocalLoop is running
			SetTimeCallback(20, [&] {
				Check(Ctrl::GetDragAndDropSource() == &src, "Drag source correctly tracked during drag");
				TuiFeedKey(K_ESCAPE);
			});

			src.StartDrag("Payload Canceled");
			Check(src.result_action == DND_NONE, "Escape cancels drag with DND_NONE");
			Check(!dst.dropped, "Target did not receive dropped data on cancel");
			Check(Ctrl::GetDragAndDropSource() == NULL, "Drag source cleared after drag ends");
		}

		// Test 5b: Drag completed to target via mouse release (SGR LeftUp)
		{
			dst.dropped = false;
			dst.hover = false;

			// Schedule mouse drag into target area, then mouse release
			SetTimeCallback(20, [&] {
				Check(Ctrl::GetDragAndDropSource() == &src, "Drag source active before drop");
				// Drag motion to (50, 10): CSI < 32 ; 50 ; 10 M
				TuiFeedInput("\033[<32;50;10M");
				Ctrl::ProcessEvents();
				Check(dst.hover, "Target detects hover during drag over its area");
				// Mouse release at (50, 10): CSI < 0 ; 50 ; 10 m
				TuiFeedInput("\033[<0;50;10m");
			});

			src.StartDrag("Payload Dropped Successfully");
			Check(src.result_action == DND_COPY, "Target accepted drop with DND_COPY action");
			Check(dst.dropped, "Target dropped flag set to true");
			Check(dst.dropped_text == "Payload Dropped Successfully", "Target received transferred payload text");
			Check(Ctrl::GetDragAndDropSource() == NULL, "Drag source cleared after drop completes");
		}

		win.Close();
		Ctrl::ProcessEvents();
	}

	Cout() << "\nALL CHECKS PASSED\n";
}
