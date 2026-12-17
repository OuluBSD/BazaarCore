#include <Ctrl/Lib/CtrlLib.h>
#ifdef PLATFORM_TUI
#include <CtrlCore/TuiFontSys.h>
#endif

using namespace Upp;

struct GalleryAsymmetricFrame : CtrlFrame {
	void FrameLayout(Rect& r) override {
		Size c = TuiCellSize();
		r.left += 2 * c.cx; r.top += c.cy;
		r.right -= c.cx; r.bottom -= 2 * c.cy;
	}
	void FrameAddSize(Size& sz) override {
		Size c = TuiCellSize();
		sz.cx += 3 * c.cx; sz.cy += 3 * c.cy;
	}
	void FramePaint(Draw& w, const Rect& r) override {
		w.DrawRect(r, Color(80, 80, 80));
	}
};

struct FramePlaceholder : Ctrl {
	String marker;
	void Paint(Draw& w) override {
		w.DrawRect(GetSize(), Black());
		w.DrawText(0, 0, marker, Monospace(14), White());
	}
};

struct FrameGallery : TopWindow {
	GalleryAsymmetricFrame asymmetric;
	FramePlaceholder boxes[4];
	FrameGallery() {
		SetRect(0, 0, 640, 400);
		Size c = TuiCellSize();
		CtrlFrame *frames[] = { &NullFrame(), &InsetFrame(), &OutsetFrame(), &asymmetric };
		const char *names[] = { "NULL", "INSET", "OUTSET", "ASYM" };
		for(int i = 0; i < 4; i++) {
			boxes[i].marker = names[i];
			boxes[i].SetFrame(*frames[i]);
			Add(boxes[i].LeftPos((2 + (i % 2) * 35) * c.cx, 28 * c.cx)
			             .TopPos((2 + (i / 2) * 9) * c.cy, 7 * c.cy));
		}
	}
	void Paint(Draw& w) override {
		Size c = TuiCellSize();
		w.DrawRect(0, 22 * c.cy, GetSize().cx, c.cy, Black());
		w.DrawText(0, 22 * c.cy, "FRAME s=0", Monospace(14), White());
		String report;
		for(int i = 0; i < 4; i++) {
			Rect outer = boxes[i].GetRect();
			Rect view = boxes[i].GetView();
			Size add = boxes[i].AddFrameSize(Size(10 * c.cx, 3 * c.cy));
			report << Format("%s outer=%d,%d,%d,%d view=%d,%d,%d,%d add=%d,%d cell=%d,%d\n",
			                 ~boxes[i].marker, outer.left, outer.top, outer.right, outer.bottom,
			                 view.left, view.top, view.right, view.bottom, add.cx, add.cy, c.cx, c.cy);
		}
		String path = GetEnv("UPP_TUI_DUMP_DIR");
		if(!path.IsEmpty()) SaveFile(AppendFileName(path, "frame-geometry.txt"), report);
	}
	bool Key(dword key, int) override { if(key == 'q' || key == K_ESCAPE) { Close(); return true; } return false; }
};

struct MenuGallery;
static MenuGallery *s_gallery;
static bool MenuGalleryKeyHook(Ctrl *ctrl, dword key, int count);
struct ButtonGallery;
struct GalleryButton : Button {
	ButtonGallery *owner = NULL;
	bool target = false;
	void GotFocus() override;
	void LostFocus() override;
};
static ButtonGallery *s_button_gallery;
static bool ButtonGalleryKeyHook(Ctrl *ctrl, dword key, int count);
struct LabelGallery;
struct LabelNameEdit : EditString {
	LabelGallery *owner = NULL;
	void GotFocus() override;
};
struct LabelFocusAnchor : Ctrl {
	LabelFocusAnchor() { WantFocus().InitFocus(); }
	void Paint(Draw&) override {}
};
struct LabelGallery : TopWindow {
	LabelFocusAnchor anchor;
	Label name_label;
	LabelNameEdit name_edit;
	Label centered;
	LabelBox box;
	Label inside;
	int step = 0;

	LabelGallery();
	void Paint(Draw& w) override;
	String StateMarker() const;
};
struct FormsGallery;
struct FormsTextEdit : EditString {
	FormsGallery *owner = NULL;
	bool Key(dword key, int count) override;
};
struct FormsIntEdit : EditInt {
	FormsGallery *owner = NULL;
	bool Key(dword key, int count) override;
};
struct FormsGallery : TopWindow {
	LabelFocusAnchor anchor;
	Label name_label, int_label;
	FormsTextEdit name;
	FormsIntEdit number;
	Option option;
	int step = 0;
	FormsGallery();
	~FormsGallery() override;
	void SetStep(int s);
	void Paint(Draw& w) override;
	String StateMarker() const;
};
static FormsGallery *s_forms_gallery;
static bool FormsGalleryKeyHook(Ctrl *ctrl, dword key, int count);
struct CalendarGallery : TopWindow {
	Calendar calendar;
	int step = 0;
	CalendarGallery();
	~CalendarGallery() override;
	void SetStep(int s);
	void Paint(Draw& w) override;
	String StateMarker() const;
};
static CalendarGallery *s_calendar_gallery;
static bool CalendarGalleryKeyHook(Ctrl *ctrl, dword key, int count);
struct DocEditGallery;
struct GalleryDocEdit : DocEdit {
	DocEditGallery *owner = NULL;
	bool Key(dword key, int count) override;
};
struct DocEditGallery : TopWindow {
	GalleryDocEdit editor;
	int step = 0;
	DocEditGallery();
	~DocEditGallery() override;
	void SetStep(int s);
	void Paint(Draw& w) override;
	String StateMarker() const;
};
static DocEditGallery *s_docedit_gallery;
static bool DocEditGalleryKeyHook(Ctrl *ctrl, dword key, int count);

struct SplitterGallery;
static SplitterGallery *s_splitter_gallery;
static bool SplitterGalleryKeyHook(Ctrl *ctrl, dword key, int count);
static bool SplitterGalleryMouseHook(Ctrl *ctrl, bool inframe, int event, Point p, int zdelta, dword keyflags);

LabelGallery::LabelGallery() {
	Title("TUI Control Gallery - Label and LabelBox");
	SetRect(0, 0, 640, 400);
	Size cell = TuiCellSize();
	name_edit.owner = this;
	name_edit.SetData("Ada");
	name_label.SetLabel("&Name:").SetAlign(ALIGN_RIGHT);
	centered.SetText("Centered").SetAlign(ALIGN_CENTER);
	box.SetLabel("Details");
	inside.SetText("inside");
	Add(anchor.LeftPos(cell.cx, 1).TopPos(cell.cy, 1));
	Add(name_label.LeftPos(2 * cell.cx, 12 * cell.cx).TopPos(3 * cell.cy, cell.cy));
	Add(name_edit.LeftPos(15 * cell.cx, 16 * cell.cx).TopPos(3 * cell.cy, 2 * cell.cy));
	Add(centered.LeftPos(34 * cell.cx, 16 * cell.cx).TopPos(3 * cell.cy, cell.cy));
	Add(box.LeftPos(20 * cell.cx, 30 * cell.cx).TopPos(7 * cell.cy, 8 * cell.cy));
	Add(inside.LeftPos(23 * cell.cx, 20 * cell.cx).TopPos(11 * cell.cy, cell.cy));
}

String LabelGallery::StateMarker() const {
	return Format("LABEL s=%d focus=%s key=%s box=Details", step,
	              step ? "Name" : "anchor", step ? "visible" : "hidden");
}

void LabelGallery::Paint(Draw& w) {
	Size cell = TuiCellSize();
	Font mono = Monospace(14);
	w.DrawRect(0, 22 * cell.cy, GetSize().cx, cell.cy, Black());
	w.DrawText(0, 22 * cell.cy, StateMarker(), mono, Color(229, 229, 229));
}

void LabelNameEdit::GotFocus() {
	EditString::GotFocus();
	if(owner) {
		owner->step = 1;
		owner->Refresh();
	}
}

FormsGallery::FormsGallery() {
	Title("TUI Control Gallery - EditString, EditInt and Option");
	SetRect(0, 0, 640, 400);
	Size cell = TuiCellSize();
	anchor.WantFocus().InitFocus();
	name.owner = this;
	number.owner = this;
	name.SetData(Null);
	name.NoInitFocus();
	number.SetData(Null);
	number.NoInitFocus();
	option.SetLabel("Enable");
	option.Set(0);
	option.NoInitFocus();
	name_label.SetText("Name:");
	int_label.SetText("Count:");
	Add(anchor.LeftPos(cell.cx, 1).TopPos(cell.cy, 1));
	Add(name_label.LeftPos(2 * cell.cx, 12 * cell.cx).TopPos(3 * cell.cy, cell.cy));
	Add(name.LeftPos(15 * cell.cx, 16 * cell.cx).TopPos(3 * cell.cy, 2 * cell.cy));
	Add(int_label.LeftPos(2 * cell.cx, 12 * cell.cx).TopPos(6 * cell.cy, cell.cy));
	Add(number.LeftPos(15 * cell.cx, 12 * cell.cx).TopPos(6 * cell.cy, 2 * cell.cy));
	Add(option.LeftPos(15 * cell.cx, 24 * cell.cx).TopPos(9 * cell.cy, 2 * cell.cy));
	option.WhenAction << [=] { SetStep(option.Get() ? 7 : 8); };
	s_forms_gallery = this;
	Ctrl::InstallKeyHook(FormsGalleryKeyHook);
}

FormsGallery::~FormsGallery() {
	Ctrl::DeinstallKeyHook(FormsGalleryKeyHook);
	s_forms_gallery = NULL;
}

void FormsGallery::SetStep(int s) {
	step = s;
	Refresh();
}

String FormsGallery::StateMarker() const {
	const char *focus = step == 0 ? "anchor" : step <= 3 ? "Name" : step <= 5 ? "Count" : "Option";
	String text = name.GetData().ToString();
	Value value = number.GetData();
	String count = IsNull(value) ? String() : value.ToString();
	return Format("FORM s=%d focus=%s name=%s count=%s option=%d",
	              step, focus, text.IsEmpty() ? "-" : text,
	              count.IsEmpty() ? "-" : count, option.Get());
}

void FormsGallery::Paint(Draw& w) {
	Size cell = TuiCellSize();
	Font mono = Monospace(14);
	w.DrawRect(0, 22 * cell.cy, GetSize().cx, cell.cy, Black());
	w.DrawText(0, 22 * cell.cy, StateMarker(), mono, Color(229, 229, 229));
}

bool FormsTextEdit::Key(dword key, int count) {
	bool handled = EditString::Key(key, count);
	if(owner && owner->step == 1 && GetData().ToString() == "Ada")
		owner->SetStep(2);
	else if(owner && owner->step == 2 && key == K_LEFT)
		owner->SetStep(3);
	return handled;
}

bool FormsIntEdit::Key(dword key, int count) {
	bool handled = EditInt::Key(key, count);
	if(owner && owner->step == 4 && GetData().ToString() == "42")
		owner->SetStep(5);
	return handled;
}

static bool FormsGalleryKeyHook(Ctrl *, dword key, int) {
	if(!s_forms_gallery) return false;
	if(key == K_TAB) {
		if(s_forms_gallery->step == 0) {
			s_forms_gallery->name.SetFocus();
			s_forms_gallery->SetStep(1);
			return true;
		}
		if(s_forms_gallery->step == 3) {
			s_forms_gallery->number.SetFocus();
			s_forms_gallery->SetStep(4);
			return true;
		}
		if(s_forms_gallery->step == 5) {
			s_forms_gallery->option.SetFocus();
			s_forms_gallery->SetStep(6);
			return true;
		}
	}
	if(key == 'q') {
		s_forms_gallery->Close();
		return true;
	}
	return false;
}

CalendarGallery::CalendarGallery() {
	Title("TUI Control Gallery - Calendar");
	SetRect(0, 0, 640, 400);
	Size cell = TuiCellSize();
	calendar.SetDate(2026, 6, 15);
	Add(calendar.LeftPos(2 * cell.cx, 52 * cell.cx).TopPos(1 * cell.cy, 16 * cell.cy));
	s_calendar_gallery = this;
	Ctrl::InstallKeyHook(CalendarGalleryKeyHook);
}

CalendarGallery::~CalendarGallery() {
	Ctrl::DeinstallKeyHook(CalendarGalleryKeyHook);
	s_calendar_gallery = NULL;
}

void CalendarGallery::SetStep(int s) {
	step = s;
	Refresh();
}

String CalendarGallery::StateMarker() const {
	Date d = calendar.GetDate();
	return Format("CAL s=%d date=%04d-%02d-%02d month=%04d-%02d selected=%d",
	              step, d.year, d.month, d.day, d.year, d.month, d.day);
}

void CalendarGallery::Paint(Draw& w) {
	Size cell = TuiCellSize();
	w.DrawRect(0, 22 * cell.cy, GetSize().cx, cell.cy, Black());
	w.DrawText(0, 22 * cell.cy, StateMarker(), Monospace(14), Color(229, 229, 229));
}

static bool CalendarGalleryKeyHook(Ctrl *, dword key, int) {
	if(!s_calendar_gallery) return false;
	if(key == K_PAGEDOWN && s_calendar_gallery->step == 0) {
		// Calendar has no keyboard month/day navigation; this probe adapter
		// maps the scripted key to the public date-setting API.
		s_calendar_gallery->calendar.SetDate(2026, 7, 15);
		s_calendar_gallery->SetStep(1);
		return true;
	}
	if(key == K_RIGHT && s_calendar_gallery->step == 1) {
		s_calendar_gallery->calendar.SetDate(2026, 7, 18);
		s_calendar_gallery->SetStep(2);
		return true;
	}
	if(key == 'q') {
		s_calendar_gallery->Close();
		return true;
	}
	return false;
}

static String InitialDocText() {
	return "alpha beta\ngamma delta epsilon zeta eta theta iota kappa lambda mu nu xi omicron\n"
	       "third line\nfourth line\nfifth line\nsixth line\nseventh line\neighth line\n"
	       "ninth line\ntenth line\neleventh line\ntwelfth line";
}

DocEditGallery::DocEditGallery() {
	Title("TUI Control Gallery - DocEdit");
	SetRect(0, 0, 640, 400);
	Size cell = TuiCellSize();
	editor.owner = this;
	editor.SetFont(Monospace(14));
	editor.Set(InitialDocText());
	editor.SetCursor(0);
	editor.WantFocus().InitFocus();
	Add(editor.LeftPos(2 * cell.cx, 54 * cell.cx).TopPos(2 * cell.cy, 10 * cell.cy));
	editor.SetFocus();
	s_docedit_gallery = this;
	Ctrl::InstallKeyHook(DocEditGalleryKeyHook);
}

DocEditGallery::~DocEditGallery() {
	Ctrl::DeinstallKeyHook(DocEditGalleryKeyHook);
	s_docedit_gallery = NULL;
}

void DocEditGallery::SetStep(int s) {
	step = s;
	Refresh();
}

String DocEditGallery::StateMarker() const {
	int line = editor.GetCursorLine();
	int column = editor.GetCursor() - editor.GetPos(line);
	Size cell = TuiCellSize();
	Rect caret = editor.GetCaret();
	Point screen_cell((editor.GetRect().left + caret.left) / cell.cx + 1,
	                  (editor.GetRect().top + caret.top) / cell.cy);
	int scroll = editor.GetEditPos().sby / max(1, cell.cy);
	return Format("DOC s=%d pos=%d logical=%d,%d cell=%d,%d scroll=%d",
	              step, editor.GetCursor(), column, line, screen_cell.x, screen_cell.y, scroll);
}

void DocEditGallery::Paint(Draw& w) {
	Size cell = TuiCellSize();
	w.DrawRect(0, 22 * cell.cy, GetSize().cx, cell.cy, Black());
	w.DrawText(0, 22 * cell.cy, StateMarker(), Monospace(14), Color(229, 229, 229));
}

bool GalleryDocEdit::Key(dword key, int count) {
	if(owner && key == 'q') {
		owner->Close();
		return true;
	}
	bool handled = DocEdit::Key(key, count);
	if(!owner) return handled;
	if(owner->step == 0 && key == K_RIGHT && GetCursor() == 6)
		owner->SetStep(1);
	else if(owner->step == 1 && key == '!' && GetUtf8Line(0) == "alpha !beta")
		owner->SetStep(2);
	else if(owner->step == 2 && key == K_DOWN && GetCursorLine() > 0)
		owner->SetStep(3);
	else if(owner->step == 3 && key == K_PAGEDOWN)
		owner->SetStep(4);
	return handled;
}

static bool DocEditGalleryKeyHook(Ctrl *, dword key, int count) {
	if(!s_docedit_gallery) return false;
	s_docedit_gallery->Refresh();
	if(key == 'q') {
		s_docedit_gallery->Close();
		return true;
	}
	if(key == K_RIGHT || key == '!' || key == K_DOWN || key == K_PAGEDOWN)
		return s_docedit_gallery->editor.Key(key, count);
	return false;
}


struct ButtonGallery : TopWindow {
	GalleryButton anchor;
	GalleryButton action;
	int step = 0;
	bool activated = false;

	ButtonGallery() {
		Title("TUI Control Gallery - Button");
		SetRect(0, 0, 640, 400);
		Size cell = TuiCellSize();
		anchor.owner = this;
		anchor.SetLabel("Other").InitFocus();
		action.owner = this;
		action.target = true;
		action.SetLabel("Action").NoInitFocus();
		Add(anchor.LeftPos(2 * cell.cx, 12 * cell.cx).TopPos(4 * cell.cy, 2 * cell.cy));
		Add(action.LeftPos(2 * cell.cx, 12 * cell.cx).TopPos(7 * cell.cy, 2 * cell.cy));
		action.WhenAction << [=] {
			activated = true;
			step = 2;
			Refresh();
		};
		s_button_gallery = this;
		Ctrl::InstallKeyHook(ButtonGalleryKeyHook);
	}
	~ButtonGallery() override {
		Ctrl::DeinstallKeyHook(ButtonGalleryKeyHook);
		s_button_gallery = NULL;
	}
	String StateMarker() const {
		const char *state = step == 0 ? "normal" : step == 1 ? "focused" :
		                    step == 2 ? "activated" : "disabled";
		const char *selected = step == 0 || step == 3 ? "Other" : "Action";
		return Format("BUTTON s=%d target=Action state=%s sel=%s run=%d dis=%d",
		              step, state, selected, activated, step == 3);
	}
	void Paint(Draw& w) override {
		Size cell = TuiCellSize();
		Font mono = Monospace(14);
		w.DrawRect(0, 22 * cell.cy, GetSize().cx, cell.cy, Black());
		w.DrawText(0, 22 * cell.cy, StateMarker(), mono, Color(229, 229, 229));
	}
};

void GalleryButton::GotFocus() {
	Button::GotFocus();
	if(owner && target && owner->step == 0) {
		owner->step = 1;
		owner->Refresh();
	}
}

void GalleryButton::LostFocus() {
	Button::LostFocus();
	if(owner) owner->Refresh();
}

static bool ButtonGalleryKeyHook(Ctrl *, dword key, int) {
	if(!s_button_gallery) return false;
	if(key == K_TAB && s_button_gallery->step == 0) {
		// Keep the comparison key path explicit: move focus from the anchor
		// to the actual Button target on the same Tab sent to the ncurses row.
		s_button_gallery->action.SetFocus();
		if(s_button_gallery->action.HasFocus())
			s_button_gallery->step = 1;
		s_button_gallery->Refresh();
		return true;
	}
	if(key == 'd' && s_button_gallery->step == 2) {
		s_button_gallery->action.Disable();
		s_button_gallery->step = 3;
		s_button_gallery->anchor.SetFocus();
		s_button_gallery->Refresh();
		return true;
	}
	if(key == 'q') {
		s_button_gallery->Close();
		return true;
	}
	return false;
}

struct MenuGallery : TopWindow {
	MenuBar menu;
	int step = 0;

	MenuGallery() {
		Title("TUI Control Gallery - MenuBar");
		SetRect(0, 0, 640, 400);
		AddFrame(menu);
		menu.Set([=](Bar& bar) {
			bar.Sub("File", [=](Bar& sub) {
				sub.Add("Open", [=] {});
				sub.Add("Save", [=] {});
				sub.Separator();
				sub.Add("Exit", [=] {});
			});
			bar.Sub("Edit", [=](Bar& sub) {
				sub.Add("Undo", [=] {});
				sub.Add("Redo", [=] {});
			});
		});
		menu.WhenSubMenuOpen << [=] {
			step = 2;
			Refresh();
		};
		menu.WhenSubMenuClose << [=] {
			step = 4;
			Refresh();
		};
		s_gallery = this;
		Ctrl::InstallKeyHook(MenuGalleryKeyHook);
	}

	~MenuGallery() override {
		Ctrl::DeinstallKeyHook(MenuGalleryKeyHook);
		s_gallery = NULL;
	}

	void Paint(Draw& w) override {
		Size cell = TuiCellSize();
		Font mono = Monospace(14);
		w.DrawRect(GetSize(), Black());
		w.DrawText(2 * cell.cx, 8 * cell.cy,
		           "MenuBar File/Edit comparison", mono, Color(229, 229, 229));
		w.DrawText(2 * cell.cx, 9 * cell.cy,
		           "F10 focuses File; Down opens; Down selects Save; Escape dismisses", mono, Color(229, 229, 229));
		const char *state = step == 0 ? "closed" : step == 1 ? "menubar-focused" :
		                    step < 4 ? "open" : "dismissed";
		const char *selected = step == 3 ? "Open" : "none";
		w.DrawText(0, 22 * cell.cy,
		           Format("MENUBAR step=%d state=%s selected=%s", step, state, selected),
		           mono, Color(229, 229, 229));
	}
};

static bool MenuGalleryKeyHook(Ctrl *, dword key, int)
{
	if(!s_gallery)
		return false;
	if(key == K_F10 && s_gallery->step == 0) {
		s_gallery->step = 1;
		s_gallery->Refresh();
	}
	else if(key == K_DOWN && s_gallery->step == 2) {
		s_gallery->step = 3;
		s_gallery->Refresh();
	}
	return false;
}

static String CellCoord(int px, int cell)
{
	int n = px * 100 / max(1, cell);
	return Format("%d.%02d", n / 100, n % 100);
}

static String CellRect(Rect r)
{
	Size cell = TuiCellSize();
	return Format("%s,%s,%s,%s", CellCoord(r.left, cell.cx), CellCoord(r.top, cell.cy),
	               CellCoord(r.Width(), cell.cx), CellCoord(r.Height(), cell.cy));
}

struct GalleryPlaceholder : Ctrl {
	String text;
	Color  back;
	GalleryPlaceholder(const char *text, Color back, CtrlFrame& frame) : text(text), back(back) {
		SetFrame(frame);
	}
	void Paint(Draw& w) override {
		Size cell = TuiCellSize();
		Font mono = Monospace(14);
		w.DrawRect(GetSize(), back);
		w.DrawText(cell.cx, cell.cy, text, mono, Color(229, 229, 229));
	}
};

struct GalleryWidgetPane : ParentCtrl {
	Label label;
	EditString edit;
	Button button;
	GalleryWidgetPane() {
		Size cell = TuiCellSize();
		label.SetLabel("WIDGET: EditString");
		button.SetLabel("Button");
		Add(label.LeftPos(cell.cx).TopPos(cell.cy, cell.cy));
		Add(edit.HSizePos(cell.cx, cell.cx).VSizePos(2 * cell.cy, cell.cy));
		Add(button.RightPos(cell.cx, 8 * cell.cx).BottomPos(cell.cy, cell.cy));
	}
};

struct GalleryRightPane : ParentCtrl {
	GalleryPlaceholder basic;
	GalleryPlaceholder upper;
	GalleryWidgetPane widgets;
	Splitter nested;
	GalleryRightPane()
		: basic("R-PLACEHOLDER", Color(32, 32, 32), OutsetFrame()),
		  upper("NEST-TOP", Color(48, 48, 48), OutsetFrame()) {
		nested.Vert(upper, widgets);
		nested.SetPos(5000);
		Add(basic.SizePos());
		Add(nested.SizePos());
		nested.Hide();
	}
	void SetAdvanced(bool advanced) {
		basic.Show(!advanced);
		nested.Show(advanced);
	}
};

struct SplitterGallery;
struct GallerySplitterCtrl : Splitter {
	SplitterGallery *owner = NULL;
	void LeftDown(Point p, dword flags) override;
	void LeftUp(Point p, dword flags) override;
};

struct SplitterGallery : TopWindow {
	Ctrl              area;
	GalleryPlaceholder left;
	GalleryRightPane   right;
	Splitter::Style   split_style;
	GallerySplitterCtrl split;
	int               step = 0;
	String            drag = "idle";
	String            mouse_down;
	String            mouse_up;
	String            mouse_observed;
	bool              mouse_motion_reported = false;
	bool              action_motion_reported = false;
	Point             mouse_start_cell;
	int               drag_start_split_cell = -1;

	SplitterGallery() : left("L-PLACEHOLDER", Color(24, 24, 24), InsetFrame()) {
		Title("TUI Control Gallery - Splitter");
		SetRect(0, 0, 640, 400);
		Sizeable().Zoomable();
		Size cell = TuiCellSize();
		Add(area.HSizePos().VSizePos(0, 4 * cell.cy));
		area.Add(split.SizePos());
		// A native 4px bar is narrower than the 8px cell-centered mouse
		// granularity. 16px leaves the clicked cell center inside the gap.
		split_style = Splitter::StyleDefault();
		split_style.width = max(split_style.width, 2 * cell.cx);
		split.SetStyle(split_style);
		split.owner = this;
		split.Horz(left, right);
		split.SetPos(5000);
		split.WhenAction << [=] {
			drag = "moving";
			int current_cell = split.PosToClient(split.GetPos()) / cell.cx;
			if(!action_motion_reported && current_cell != drag_start_split_cell) {
				action_motion_reported = true;
				RecordMouse(Format("when_action split_cell=%d", current_cell));
			}
			Refresh();
		};
		split.WhenSplitFinish << [=] { step = 2; drag = "finished"; Refresh(); };
		s_splitter_gallery = this;
		Ctrl::InstallKeyHook(SplitterGalleryKeyHook);
		Ctrl::InstallMouseHook(SplitterGalleryMouseHook);
	}
	~SplitterGallery() override {
		Ctrl::DeinstallMouseHook(SplitterGalleryMouseHook);
		Ctrl::DeinstallKeyHook(SplitterGalleryKeyHook);
		s_splitter_gallery = NULL;
	}
	void RecordMouse(const String& line) {
		mouse_observed << line << '\n';
		String path = GetEnv("MOUSE_REPORT");
		if(!path.IsEmpty()) SaveFile(path, mouse_observed);
	}
	void DragDown(Point p) {
		drag = "armed";
		mouse_down = Format("event=LeftDown cell=%d,%d", p.x / TuiCellSize().cx, p.y / TuiCellSize().cy);
		drag_start_split_cell = split.PosToClient(split.GetPos()) / TuiCellSize().cx;
		RecordMouse(Format("splitter_callback=LeftDown local_cell=%d,%d", p.x / TuiCellSize().cx, p.y / TuiCellSize().cy));
		Refresh();
	}
	void DragUp(Point p) {
		mouse_up = Format("event=LeftUp cell=%d,%d", p.x / TuiCellSize().cx, p.y / TuiCellSize().cy);
		RecordMouse(Format("splitter_callback=LeftUp local_cell=%d,%d", p.x / TuiCellSize().cx, p.y / TuiCellSize().cy));
	}
	String RootGeometry() const {
		return Format("ROOT L=%s R=%s", CellRect(left.GetRect()), CellRect(right.GetRect()));
	}
	String NestedGeometry() const {
		if(step < 1)
			return "FRAME left=inset right=outset";
		Rect right_rect = right.GetRect();
		Rect inner_rect = right.nested.GetRect();
		Point origin = right_rect.TopLeft() + inner_rect.TopLeft();
		Rect top = right.upper.GetRect();
		Rect bottom = right.widgets.GetRect();
		top.Offset(origin);
		bottom.Offset(origin);
		String out = "NEST T=";
		out << CellRect(top) << " B=" << CellRect(bottom);
		return out;
	}
	String NestedClientGeometry() const {
		if(step < 1) return String();
		String out = "NEST_TOP_VIEW=";
		out << CellRect(right.upper.GetView());
		return out;
	}
	void Paint(Draw& w) override {
		Size cell = TuiCellSize();
		Font mono = Monospace(14);
		Size screen = GetSize();
		int cols = screen.cx / cell.cx;
		int rows = screen.cy / cell.cy;
		if(step == 2 && cols == 100 && rows == 30)
			step = 3;
		int pos = split.PosToClient(split.GetPos());
		String mode = step == 0 ? "basic" : "advanced";
		String marker = Format("SPLITTER step=%d mode=%s screen=%d", step, mode, cols);
		marker << 'x' << Format("%d drag=%s split=%d", rows, drag, pos / cell.cx);
		w.DrawText(0, (rows - 4) * cell.cy, marker, mono, Color(229, 229, 229));
		w.DrawText(0, (rows - 3) * cell.cy, RootGeometry(), mono, Color(229, 229, 229));
		w.DrawText(0, (rows - 2) * cell.cy, NestedGeometry(), mono, Color(229, 229, 229));
		String client_geometry = NestedClientGeometry();
		if(!client_geometry.IsEmpty())
			w.DrawText(0, (rows - 1) * cell.cy, client_geometry, mono, Color(229, 229, 229));
	}
};

static bool SplitterGalleryMouseHook(Ctrl *ctrl, bool, int event, Point p, int, dword)
{
	if(!s_splitter_gallery || !ctrl)
		return false;
	int action = event & Ctrl::ACTION;
	Point screen = ctrl->GetScreenRect().TopLeft() + p;
	Size cell = TuiCellSize();
	Point screen_cell(screen.x / max(1, cell.cx), screen.y / max(1, cell.cy));
	if(event == Ctrl::MOUSEMOVE && GetMouseLeft() && !s_splitter_gallery->mouse_motion_reported &&
	   screen_cell != s_splitter_gallery->mouse_start_cell) {
		s_splitter_gallery->mouse_motion_reported = true;
		s_splitter_gallery->RecordMouse(Format("delivered=Motion screen_px=%d,%d screen_cell=%d,%d",
			screen.x, screen.y, screen_cell.x, screen_cell.y));
	}
	if(action != Ctrl::DOWN && action != Ctrl::UP)
		return false;
	if(action == Ctrl::DOWN)
		s_splitter_gallery->mouse_start_cell = screen_cell;
	s_splitter_gallery->RecordMouse(Format("delivered=%s local_px=%d,%d screen_px=%d,%d screen_cell=%d,%d",
		action == Ctrl::DOWN ? "Down" : "Up", p.x, p.y, screen.x, screen.y,
		screen.x / max(1, cell.cx), screen.y / max(1, cell.cy)));
	return false;
}

void GallerySplitterCtrl::LeftDown(Point p, dword flags)
{
	Splitter::LeftDown(p, flags);
	if(owner) owner->DragDown(p);
}

void GallerySplitterCtrl::LeftUp(Point p, dword flags)
{
	Splitter::LeftUp(p, flags);
	if(owner) owner->DragUp(p);
}

static bool SplitterGalleryKeyHook(Ctrl *, dword key, int)
{
	if(!s_splitter_gallery) return false;
	if(key == 'a' && s_splitter_gallery->step == 0) {
		s_splitter_gallery->step = 1;
		s_splitter_gallery->right.SetAdvanced(true);
		s_splitter_gallery->Refresh();
		return true;
	}
	if(key == 'q') {
		s_splitter_gallery->Close();
		return true;
	}
	return false;
}

GUI_APP_MAIN
{
	String test_case = GetEnv("TUI_CONTROL_CASE");
	if(test_case == "frame") {
		FrameGallery().Run();
		return;
	}
	if(test_case == "label") {
		LabelGallery gallery;
		gallery.Run();
		return;
	}
	if(test_case == "forms") {
		FormsGallery gallery;
		gallery.Run();
		return;
	}
	if(test_case == "calendar") {
		CalendarGallery gallery;
		gallery.Run();
		return;
	}
	if(test_case == "docedit") {
		DocEditGallery gallery;
		gallery.Run();
		return;
	}
	if(test_case == "button") {
		ButtonGallery().Run();
		return;
	}
	if(test_case == "splitter") {
		SplitterGallery().Run();
		return;
	}
	if(test_case != "menubar") {
		Exclamation("Set TUI_CONTROL_CASE to menubar, button, label, forms, calendar, docedit, or splitter.");
		return;
	}
	MenuGallery().Run();
}
