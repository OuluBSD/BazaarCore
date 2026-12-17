#include "GroupedToolBar.h"

namespace Upp {

// U++ Vector is move-only here; copy element-wise.
template <class T>
static Vector<T> CloneVec(const Vector<T>& v)
{
	Vector<T> r;
	for(const T& x : v)
		r.Add(x);
	return r;
}

// ---------- GroupHandle ----------

void GroupedToolBar::GroupHandle::Paint(Draw& w)
{
	if(hidden)
		return;
	Size sz = GetSize();
	w.DrawRect(sz, Blend(SColorFace(), SColorPaper(), 200));
	Color c = Blend(SColorShadow(), SColorText(), 120);
	int cx = sz.cx / 2;
	for(int y = 4; y < sz.cy - 3; y += 4) {
		w.DrawRect(cx - 2, y, 1, 1, c);
		w.DrawRect(cx + 1, y, 1, 1, c);
	}
}

void GroupedToolBar::GroupHandle::LeftDown(Point p, dword)
{
	if(hidden)
		return;
	drag_origin = p;
	SetCapture();
}

void GroupedToolBar::GroupHandle::MouseMove(Point p, dword)
{
	if(!HasCapture() || hidden)
		return;
	if(abs(p.x - drag_origin.x) + abs(p.y - drag_origin.y) > HorzLayoutZoom(3)) {
		ReleaseCapture();
		if(WhenStartDrag)
			WhenStartDrag(group);
	}
}

void GroupedToolBar::GroupHandle::LeftUp(Point, dword)
{
	if(HasCapture())
		ReleaseCapture();
}

// ---------- FillHost ----------

Size GroupedToolBar::FillHost::GetMinSize() const
{
	Size sz(0, 0);
	if(show_handle && handle)
		sz.cx += handle->GetMinSize().cx;
	if(content) {
		Size csz = content->GetMinSize();
		sz.cx += csz.cx;
		sz.cy = max(sz.cy, csz.cy);
	}
	if(show_handle && handle)
		sz.cy = max(sz.cy, handle->GetMinSize().cy);
	return sz;
}

void GroupedToolBar::FillHost::Layout()
{
	int x = 0;
	Size sz = GetSize();
	if(handle) {
		if(show_handle) {
			Size hsz = handle->GetMinSize();
			handle->Show();
			handle->SetRect(x, (sz.cy - hsz.cy) / 2, hsz.cx, hsz.cy);
			x += hsz.cx;
		}
		else
			handle->Hide();
	}
	if(content) {
		Size csz = content->GetMinSize();
		content->SetRect(x, (sz.cy - csz.cy) / 2, max(sz.cx - x, 0), csz.cy);
	}
}

void GroupedToolBar::FillHost::Set(GroupHandle& h, Ctrl& c, bool show)
{
	handle = &h;
	content = &c;
	show_handle = show;
	if(h.GetParent() != this)
		Add(h);
	if(c.GetParent() != this)
		Add(c);
	RefreshLayout();
}

// ---------- GroupedToolBar ----------

GroupedToolBar::GroupedToolBar()
{
	ButtonKind(ToolButton::RIGHTLABEL);
}

int GroupedToolBar::AddGroup(const char *name, Vector<String> actions, bool right, bool show_handle, Ctrl *fill)
{
	int id = group.GetCount();
	Group& g = group.Add();
	g.name = name;
	g.actions = CloneVec(actions);
	g.right = right;
	g.show_handle = show_handle;
	g.fill = fill;
	if(fill)
		g.right = false;   // fill groups live on the left side
	g.handle.group = id;
	g.handle.WhenStartDrag = callback(this, &GroupedToolBar::StartGroupDrag);
	if(g.right)
		right_order.Add(id);
	else
		left_order.Add(id);
	Rebuild();
	return id;
}

void GroupedToolBar::RemoveFrom(Vector<int>& order, int id)
{
	for(int i = 0; i < order.GetCount(); i++)
		if(order[i] == id) {
			order.Remove(i);
			return;
		}
}

void GroupedToolBar::RebuildOrder()
{
	left_order.Clear();
	right_order.Clear();
	for(int i = 0; i < group.GetCount(); i++)
		(group[i].right ? right_order : left_order).Add(i);
}

void GroupedToolBar::AddGroupItems(Bar& bar, int id, bool right, bool first_on_right, bool first_on_left)
{
	Group& g = group[id];
	bool show = g.show_handle && !hide_handles;
	if(right) {
		if(first_on_right)
			bar.ToolGapRight();
		else if(show && !bar.IsEmpty()) {
			if(spacer_used >= spacers.GetCount())
				spacers.Add();
			bar.Add(spacers[spacer_used++], 6);
		}
	}
	else if(show && !bar.IsEmpty())
		bar.ToolSeparator();

	g.handle.hidden = !show;
	if(g.fill) {
		g.host.Set(g.handle, *g.fill, show);
		bar.Add(g.host, INT_MAX, g.fill->GetStdSize().cy);
		return;
	}
	if(show)
		bar.Add(g.handle, g.handle.GetMinSize());
	for(const String& action : g.actions) {
		String text = g.name + "/" + action;
		bar.Add(text, Null, [=] {
			if(WhenAction)
				WhenAction(text);
		});
	}
}

void GroupedToolBar::Rebuild()
{
	Set([this](Bar& bar) {
		spacer_used = 0;
		bool first = true;
		for(int id : left_order) {
			AddGroupItems(bar, id, false, false, first);
			first = false;
		}
		bool first_right = true;
		for(int id : right_order) {
			AddGroupItems(bar, id, true, first_right, false);
			first_right = false;
		}
	});
}

int GroupedToolBar::FindInsertPos(const Vector<int>& order, int mouse_screen_x, int skip_id) const
{
	for(int i = 0; i < order.GetCount(); i++) {
		int id = order[i];
		if(id == skip_id)
			continue;
		Rect r = group[id].handle.GetScreenRect();
		if(!r.IsEmpty() && mouse_screen_x < r.CenterPoint().x)
			return i;
	}
	return order.GetCount();
}

bool GroupedToolBar::MoveGroupTo(int id, bool to_right, int pos)
{
	if(id < 0 || id >= group.GetCount())
		return false;
	if(group[id].fill)
		to_right = false;
	Vector<int> old_left = CloneVec(left_order);
	Vector<int> old_right = CloneVec(right_order);
	RemoveFrom(left_order, id);
	RemoveFrom(right_order, id);
	Vector<int>& target = to_right ? right_order : left_order;
	pos = minmax(pos, 0, target.GetCount());
	target.Insert(pos, id);
	group[id].right = to_right;
	return old_left != left_order || old_right != right_order;
}

void GroupedToolBar::StartGroupDrag(int id)
{
	if(id < 0 || id >= group.GetCount())
		return;
	dragging_group = id;
	drag_left_backup = CloneVec(left_order);
	drag_right_backup = CloneVec(right_order);
	if(WhenStatus)
		WhenStatus("Dragging group: " + group[id].name);
	int q = group[id].handle.DoDragAndDrop(InternalClip(group[id].handle, "toolbar-group"), Null, DND_MOVE);
	if(q != DND_MOVE) {
		left_order = CloneVec(drag_left_backup);
		right_order = CloneVec(drag_right_backup);
		Rebuild();
		if(WhenStatus)
			WhenStatus("Drag canceled");
	}
	dragging_group = -1;
}

void GroupedToolBar::HandleGroupDrop(Point p, PasteClip& d)
{
	if(!AcceptInternal<GroupHandle>(d, "toolbar-group"))
		return;
	const GroupHandle& src = GetInternal<GroupHandle>(d);
	int id = src.group;
	if(id < 0 || id >= group.GetCount())
		return;
	Point ps = p + GetScreenRect().TopLeft();
	Rect tr = GetScreenRect();
	if(!tr.Contains(ps))
		return;
	d.SetAction(DND_MOVE);
	bool to_right = ps.x - tr.left >= tr.GetWidth() / 2;
	if(group[id].fill)
		to_right = false;
	const Vector<int>& target = to_right ? right_order : left_order;
	int pos = FindInsertPos(target, ps.x, id);
	if(MoveGroupTo(id, to_right, pos)) {
		Rebuild();
		if(WhenStatus)
			WhenStatus(d.IsPaste()
				? Format("Moved group '%s' to %s side at position %d", group[id].name, to_right ? "right" : "left", pos)
				: Format("Preview: '%s' -> %s @%d", group[id].name, to_right ? "right" : "left", pos));
	}
}

void GroupedToolBar::DragAndDrop(Point p, PasteClip& d)
{
	HandleGroupDrop(p, d);
}

void GroupedToolBar::FrameDragAndDrop(Point p, PasteClip& d)
{
	HandleGroupDrop(p, d);
}

void GroupedToolBar::Layout()
{
	ToolBar::Layout();
	int cx = GetSize().cx;
	if(cx > 0 && cx != last_cx && dragging_group < 0) {
		last_cx = cx;
		Rebuild();
	}
}

void GroupedToolBar::ChildMouseEvent(Ctrl *child, int event, Point p, int zdelta, dword keyflags)
{
	ToolBar::ChildMouseEvent(child, event, p, zdelta, keyflags);
	if(event != RIGHTDOWN || !WhenEmptyRightDown)
		return;
	Point tp = p + child->GetRect().TopLeft();
	Ctrl *q = Ctrl::GetVisibleChild(this, tp, false);
	if(dynamic_cast<ToolButton *>(q))
		return;
	WhenEmptyRightDown(tp);
}

GroupedToolBar::LayoutState GroupedToolBar::CaptureLayout() const
{
	LayoutState st;
	st.group_count = group.GetCount();
	st.left_order = CloneVec(left_order);
	st.right_order = CloneVec(right_order);
	st.hide_handles = hide_handles;
	return st;
}

void GroupedToolBar::ApplyLayout(const LayoutState& st)
{
	if(st.version != 2 || st.group_count != group.GetCount()) {
		RebuildOrder();
		return;
	}
	Vector<int> used;
	used.SetCount(group.GetCount(), 0);
	left_order.Clear();
	right_order.Clear();
	for(int id : st.left_order)
		if(id >= 0 && id < group.GetCount() && !used[id]) {
			used[id] = 1;
			group[id].right = false;
			left_order.Add(id);
		}
	for(int id : st.right_order)
		if(id >= 0 && id < group.GetCount() && !used[id]) {
			used[id] = 1;
			group[id].right = true;
			right_order.Add(id);
		}
	for(int id = 0; id < group.GetCount(); id++)
		if(!used[id]) {
			if(group[id].right)
				right_order.Add(id);
			else
				left_order.Add(id);
		}
	// Fill groups always stay on the left side at the front.
	for(int id = 0; id < group.GetCount(); id++)
		if(group[id].fill) {
			RemoveFrom(right_order, id);
			RemoveFrom(left_order, id);
			group[id].right = false;
			left_order.Insert(0, id);
		}
	hide_handles = st.hide_handles;
}

bool GroupedToolBar::SaveLayoutJson(const String& path) const
{
	return StoreAsJsonFile(CaptureLayout(), path, true);
}

bool GroupedToolBar::LoadLayoutJson(const String& path)
{
	LayoutState st;
	if(!LoadFromJsonFile(st, path))
		return false;
	ApplyLayout(st);
	Rebuild();
	return true;
}

}
