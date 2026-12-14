# Manager

Manager stores project plans as JSON under `<visibility-root>/<organization>/<project>/`. `private` projects use the private Plans root; `public` projects use the public root. New projects default to private, regardless of organization name. Defaults are `~/Plans` and `~/OuluBSD/Plans`; configure roots in `~/.config/manager/config.json`.

```
mgr add project OuluBSD/BazaarCore
mgr add project OuluBSD/Orchestrator visibility public
mgr config get roots
mgr config set root private ~/SeppoPakonen/Plans
mgr config set root public ~/OuluBSD/Plans
mgr add phase OuluBSD/BazaarCore "Foundation"
mgr add task OuluBSD/BazaarCore 1 "First task"
mgr list task OuluBSD/BazaarCore --status open,blocked --search build --group-by phase --verbose
AI_AGENT=1 mgr list task OuluBSD/BazaarCore --status open --raw --verbose
mgr roadmap add OuluBSD/BazaarCore 1.0.0
mgr roadmap link OuluBSD/BazaarCore 1.0.0 1
mgr roadmap show OuluBSD/BazaarCore 1.0.0
mgr set task OuluBSD/BazaarCore 1 1 status done
mgr todo add personal/Orchestrator --text "Review the next project"
mgr todo list personal/Orchestrator
mgr todo next personal/Orchestrator
```

Versions have numeric major, minor-group and minor components. `roadmap list`, `show`, `link`, and `unlink` manage the checklist; its check marks reflect task status. Projects, phases, tasks and roadmap versions have separate JSON files. Existing `./mgr/projects` data and Markdown plans are not migrated automatically. Manager git commands operate on the configured root: `mgr git commit` stages all changes there and generates the commit message from the diff; `pull` and `push` pass extra arguments to git. A commit includes every project in the root, so concurrent agent updates are committed together. Names of stage, task, issue and thread records come from their titles; `git commit` messages list those names.

Build with `uppbuilder Manager` in BazaarCore.

Task lists hide `done` tasks by default and show sequence, status and title. `--all` includes completed tasks; `--verbose` (or `-v`) adds descriptions. Humans get a compact, colorized terminal list by default; setting `AI_AGENT` or `AGENT` selects raw JSON for agent-friendly parsing. Override with `--pretty`/`-p` or `--raw`/`-r`. `--status open,blocked` filters by comma-separated statuses, `--search <text>` searches title, description, details, instructions, result and status case-insensitively, and `--group-by phase` groups the pretty list. JSON stays a flat `tasks` array and includes `project` and filtered `count` metadata; verbose JSON includes `result` and `link_next_task`.

## Root routing and Git

`mgr config set root <path>` is a compatibility alias for setting the private root. Set both explicitly with `mgr config set root private <path>` and `mgr config set root public <path>`. Inspect them using `mgr config get roots`. Set project visibility with `mgr add project <org/repo> visibility public` or `mgr set project <org/repo> visibility public`; changing visibility moves the entire project directory. Manager refuses duplicate project IDs across configured roots.

`mgr git commit/pull/push --visibility private|public` operates only on the selected Plans repository. Commit stages all changes in that root. Review public-root changes before pushing.

## Orchestrator todos

Todo lists belong to `personal/Orchestrator` (private) or `OuluBSD/Orchestrator` (public); Plans projects are reserved for work about their respective repositories. An item can have custom text, a task reference, or both. Dependencies can refer to an ID in the same list or a todo in another project as `<org>/<repo>/<todo-id>`. Multiple items may be active.

```sh
mgr todo add personal/Orchestrator --text "Investigate build failure" --priority 2
mgr todo add personal/Orchestrator --task OuluBSD/BazaarCore/5/22 --text "Implement linked task" --depends-on 1
mgr todo list personal/Orchestrator
mgr todo next personal/Orchestrator
mgr todo dependency personal/Orchestrator 13 add OuluBSD/Orchestrator/2
mgr todo activate personal/Orchestrator 1
mgr todo note personal/Orchestrator 1 add "Files: ...; next: ..."
mgr todo note personal/Orchestrator 1 list
mgr todo dependency personal/Orchestrator 2 add 1
mgr todo done personal/Orchestrator 1
mgr todo validate personal/Orchestrator
```

All dependencies, including cross-project ones, must be done before an open item is ready or activated. Private lists may depend on public or private todos; public lists may depend only on explicitly public projects. Cross-project cycles are detected across available linked projects. If a target Plans root or todo is unavailable on a machine, the dependency remains blocked; `todo validate` reports it without preventing other list items from being used. `next` computes a stable topological order, choosing the smallest priority number among currently available items; missing priorities follow numbered items and item ID breaks ties. `list` and `next` persist/reuse ordered IDs in `todos/order.json`; the cache signature includes cross-project todo states so completion elsewhere invalidates it. Item JSON remains authoritative, and changes to IDs, states, priorities or dependency edges rebuild the cache. Corrupt caches are rebuilt; cycles and invalid dependencies prevent selection. Notes are timestamped, append-only and may be added only to an active item addressed by its ID. Task references are validated but do not mirror task status.

**Public data warning:** Todo text, references and notes in a public Plans root become public when committed/pushed. Never store secrets, private project details, private paths or private task references in public Orchestrator data. Public Orchestrator may reference only projects explicitly classified public.

## Project memory

Named text records store reusable project context in `<root>/<org>/<project>/memory/` as JSON. Names are case-sensitive and may contain spaces; quote names and text in the shell. `add` requires a new name, `set` replaces an existing record, and `get` prints the stored text exactly.

```sh
mgr memory add OuluBSD/BazaarCore "Build notes" "Shared project context"
mgr memory list OuluBSD/BazaarCore
mgr memory get OuluBSD/BazaarCore "Build notes"
mgr memory set OuluBSD/BazaarCore "Build notes" "Updated context"
mgr memory delete OuluBSD/BazaarCore "Build notes"
```

## Issues

Issues are project-scoped, numbered work items in `<root>/<org>/<project>/issues/`. Each has a title, description, free-form status (default `open`) and references. Link project tasks and commit SHAs to keep related work together; links are bookkeeping and do not change task status.

```sh
mgr issue add OuluBSD/BazaarCore "Crash on start" "Happens after update"
mgr issue list OuluBSD/BazaarCore
mgr issue list OuluBSD/BazaarCore open
mgr issue link OuluBSD/BazaarCore 1 task 1
mgr issue link OuluBSD/BazaarCore 1 commit abc1234
mgr issue unlink OuluBSD/BazaarCore 1 commit abc1234
mgr issue set OuluBSD/BazaarCore 1 status resolved
mgr issue set OuluBSD/BazaarCore 1 references "See memory: Conventions"
mgr issue show OuluBSD/BazaarCore 1
mgr issue delete OuluBSD/BazaarCore 1
```

Commit links accept 4-40 hexadecimal characters, so short and full SHAs both work. Use `mgr --help` for the exact grammar.

## Thread handoff

`mgr tutorial` explains project memory, phases, tasks, roadmap and thread handoffs. Threads are project-scoped named records in `threads/`; use one for each agent or work stream to keep a continuing handoff.

```sh
mgr thread add OuluBSD/BazaarCore planner
mgr thread set OuluBSD/BazaarCore planner next-moves "Review open tasks"
mgr thread get OuluBSD/BazaarCore planner next-moves
mgr thread show OuluBSD/BazaarCore planner
mgr thread list OuluBSD/BazaarCore
mgr thread delete OuluBSD/BazaarCore planner
```

Fields are `context-files`, `next-moves`, `done`, `task-tree`, `blockers`, `decisions`, `verification`, `questions` and `references`. Each is free text; `set` replaces one field and `get` prints it exactly. Names are case-sensitive. Thread records do not claim tasks or update their status automatically. Keep handoffs current and refer to task IDs and shared project memory where useful. Concurrent writers to the same thread can overwrite each other's changes.
