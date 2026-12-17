#ifndef _GroupedToolBar_GroupedToolBar_h_
#define _GroupedToolBar_GroupedToolBar_h_

#include <CtrlLib/CtrlLib.h>

namespace Upp {

// Zero-logic spacer between right-side groups. A Ctrl item keeps BarCtrl's right-gap width
// loop counting the whole right block (a ToolSeparator would stop that loop).
class GroupedSpacer : public Ctrl {
public:
	Size GetMinSize() const override { return Size(HorzLayoutZoom(6), 1); }
	void Paint(Draw& w) override
	{
		Size sz = GetSize();
		w.DrawRect(sz.cx / 2, 2, 1, max(sz.cy - 4, 0), SColorShadow());
	}
};

// Grouped toolbar: each group has an optional drag handle and action buttons, groups can be
// reordered within a side or moved across sides by drag and drop, and the right side is
// right-aligned. Layout state can be captured to / restored from JSON (versioned, stale-ID safe).
class GroupedToolBar : public ToolBar {
public:
	struct LayoutState {
		int         version = 2;
		int         group_count = 0;
		Vector<int> left_order;
		Vector<int> right_order;
		bool        hide_handles = false;

		void Jsonize(JsonIO& jio)
		{
			jio("version", version)
			   ("group_count", group_count)
			   ("left_order", left_order)
			   ("right_order", right_order)
			   ("hide_handles", hide_handles);
		}

		void Serialize(Stream& s)
		{
			s / version;
			s % group_count % left_order % right_order % hide_handles;
		}
	};

	// Group id returned by AddGroup. Fill groups host one Ctrl (e.g. a DropList) and take the
	// remaining width; only one fill group should be used and it is kept on the left side.
	int  AddGroup(const char *name, Vector<String> actions, bool right, bool show_handle = true, Ctrl *fill = NULL);

	void SetHideHandles(bool b)            { hide_handles = b; Rebuild(); }
	bool GetHideHandles() const            { return hide_handles; }

	// Moves a group to the given side at position pos (clamped); used by drag and drop and by
	// the application (e.g. a checkbox that forces one group to the right side).
	bool MoveGroupTo(int id, bool to_right, int pos);

	LayoutState CaptureLayout() const;
	void        ApplyLayout(const LayoutState& st);
	bool        SaveLayoutJson(const String& path) const;
	bool        LoadLayoutJson(const String& path);
	void        Rebuild();

	Callback1<String> WhenAction;          // action text, e.g. "File/New"
	Callback1<String> WhenStatus;          // user-visible status messages
	Callback1<Point>  WhenEmptyRightDown;  // right click on a non-button area (toolbar coords)

	const Vector<int>& LeftOrder() const   { return left_order; }
	const Vector<int>& RightOrder() const  { return right_order; }
	int  GroupCount() const                { return group.GetCount(); }

	GroupedToolBar();

	void Layout() override;
	void ChildMouseEvent(Ctrl *child, int event, Point p, int zdelta, dword keyflags) override;

private:
	struct GroupHandle : Ctrl {
		int          group = -1;
		bool         hidden = false;
		Callback1<int> WhenStartDrag;
		Point        drag_origin;

		Size GetMinSize() const override
		{
			return hidden ? Size(0, 0) : Size(HorzLayoutZoom(10), VertLayoutZoom(20));
		}
		void Paint(Draw& w) override;
		void LeftDown(Point p, dword) override;
		void MouseMove(Point p, dword) override;
		void LeftUp(Point, dword) override;
		GroupHandle() { NoWantFocus(); }
	};

	struct FillHost : ParentCtrl {
		GroupHandle *handle = NULL;
		Ctrl        *content = NULL;
		bool         show_handle = true;
		Size GetMinSize() const override;
		void Layout() override;
		void Set(GroupHandle& h, Ctrl& c, bool show);
		FillHost() { NoWantFocus(); }
	};

	struct Group {
		String         name;
		Vector<String> actions;
		bool           right = false;
		bool           show_handle = true;
		Ctrl          *fill = NULL;
		FillHost       host;
		GroupHandle    handle;
	};

	void BuildSide(Bar& bar, bool right);
	void AddGroupItems(Bar& bar, int id, bool right, bool first_on_right, bool first_on_left);
	void StartGroupDrag(int id);
	void HandleGroupDrop(Point p, PasteClip& d);
	void DragAndDrop(Point p, PasteClip& d) override;
	void FrameDragAndDrop(Point p, PasteClip& d) override;
	int  FindInsertPos(const Vector<int>& order, int mouse_screen_x, int skip_id) const;
	void RebuildOrder();
	void RemoveFrom(Vector<int>& order, int id);

	Array<Group>       group;
	Vector<int>        left_order;
	Vector<int>        right_order;
	Vector<int>        drag_left_backup;
	Vector<int>        drag_right_backup;
	Array<GroupedSpacer> spacers;
	int                spacer_used = 0;
	int                dragging_group = -1;
	int                last_cx = -1;
	bool               hide_handles = false;
	bool               building = false;
};

}

#endif
