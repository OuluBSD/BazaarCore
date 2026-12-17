#include <CtrlLib/CtrlLib.h>
#include <Ctrl/GroupedToolBar/GroupedToolBar.h>

using namespace Upp;

// Thin demo of the optional Ctrl/GroupedToolBar package: groups, right alignment, drag and drop,
// JSON layout (package) and binary layout (demo-only persistence).
struct ToolBarApp : TopWindow {
	typedef ToolBarApp CLASSNAME;

	GroupedToolBar toolbar;
	StatusBar      status;
	Option         hide_handles;
	Option         right_search;
	DropList       variables;
	int            variables_group = -1;
	int            actions_group = -1;

	void OnAction(String text) { status = "Action: " + text; }
	void OnStatus(String text) { status = text; }

	String JsonFile() const { return GetDataFile("toolbar_layout.json"); }
	String BinFile() const  { return GetDataFile("toolbar_layout.bin"); }

	bool SaveLayoutBin()
	{
		FileOut out(BinFile());
		if(!out.IsOpen())
			return false;
		GroupedToolBar::LayoutState st = toolbar.CaptureLayout();
		st.Serialize(out);
		return !out.IsError();
	}

	bool LoadLayoutBin()
	{
		FileIn in(BinFile());
		if(!in.IsOpen())
			return false;
		GroupedToolBar::LayoutState st;
		st.Serialize(in);
		if(in.IsError())
			return false;
		toolbar.ApplyLayout(st);
		toolbar.Rebuild();
		return true;
	}

	void ToolbarContextMenu(Point p)
	{
		MenuBar::Execute(&toolbar, [=](Bar& bar) {
			bar.Add("Lock Group Handles", [=] {
				toolbar.SetHideHandles(!toolbar.GetHideHandles());
				hide_handles = toolbar.GetHideHandles();
				status = toolbar.GetHideHandles() ? "Handle visuals hidden" : "Handle visuals shown";
			}).Check(toolbar.GetHideHandles());
			bar.Separator();
			bar.Add("Save Layout (JSON)", [=] { status = toolbar.SaveLayoutJson(JsonFile()) ? "Saved JSON layout" : "JSON save failed"; });
			bar.Add("Load Layout (JSON)", [=] { status = toolbar.LoadLayoutJson(JsonFile()) ? "Loaded JSON layout" : "JSON load failed"; });
			bar.Add("Save Layout (Binary)", [=] { status = SaveLayoutBin() ? "Saved binary layout" : "Binary save failed"; });
			bar.Add("Load Layout (Binary)", [=] { status = LoadLayoutBin() ? "Loaded binary layout" : "Binary load failed"; });
		}, toolbar.GetScreenRect().TopLeft() + p);
	}

	void ToggleSearchSide()
	{
		bool to_right = right_search.Get();
		int pos = to_right ? 0 : toolbar.LeftOrder().GetCount();
		toolbar.MoveGroupTo(actions_group, to_right, pos);
		toolbar.Rebuild();
		status = "Search group moved by option";
	}

	ToolBarApp()
	{
		Title("ToolBar: grouped, right aligned, draggable");
		Sizeable().Zoomable();

		variables.Add("alpha");
		variables.Add("beta");
		variables.Add("gamma");
		variables.Add("delta");
		variables.Add("epsilon");
		variables.SetIndex(0);
		variables.SetMinSize(Size(HorzLayoutZoom(180), variables.GetStdSize().cy));

		variables_group = toolbar.AddGroup("Variables", {}, false, true, &variables);
		toolbar.AddGroup("File", { "New", "Open", "Save" }, true, true);
		toolbar.AddGroup("Edit", { "Undo", "Redo", "Find" }, true, true);
		actions_group = toolbar.AddGroup("Search", { "Find", "Next", "Prev" }, true, true);
		toolbar.AddGroup("Run", { "Build", "Run" }, true, true);
		toolbar.AddGroup("Window", { "Split", "Focus" }, true, true);

		toolbar.WhenAction = callback(this, &ToolBarApp::OnAction);
		toolbar.WhenStatus = callback(this, &ToolBarApp::OnStatus);
		toolbar.WhenEmptyRightDown = THISBACK(ToolbarContextMenu);

		if(!toolbar.LoadLayoutJson(JsonFile()))
			if(LoadLayoutBin())
				;
		hide_handles = toolbar.GetHideHandles();

		AddFrame(toolbar);
		AddFrame(status);
		toolbar.Rebuild();

		Add(hide_handles.SetLabel("Hide handle visuals")
		      .LeftPosZ(8, 180).TopPosZ(10, 20));
		hide_handles.WhenAction = [=] {
			toolbar.SetHideHandles(hide_handles.Get());
			status = hide_handles.Get() ? "Handle visuals hidden" : "Handle visuals shown";
		};

		Add(right_search.SetLabel("Search group on right")
		      .LeftPosZ(200, 180).TopPosZ(10, 20));
		right_search = true;
		right_search.WhenAction = THISBACK(ToggleSearchSide);

		status = "Drag a handle to reorder groups. Drop left/right to move side.";
	}
};

GUI_APP_MAIN
{
	ToolBarApp().Run();
}
