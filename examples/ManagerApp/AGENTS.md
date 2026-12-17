# ManagerApp

Browser for the Manager store: organisations, repositories, phases, tasks and packages.

- Build as `GUI TUI` (terminal) or `GUI` (window) with the same sources.
- Keys: Enter opens a container, Backspace goes up, Escape quits, Ctrl+R reloads.
- Quick edits live in the menu (Task, Package, Project). They write through ManagerStore.
- NavModel.{h,cpp} is headless (no Ctrl) and holds the navigation and edits.
- Data root comes from `Manager config`; no organisation names are hard-coded.
