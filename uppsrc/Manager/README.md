# Manager

Manager stores project plans as JSON under `<root>/<organization>/<project>/`. Use `personal` for personal projects. The default root is `~/Plans`; `mgr config set root <path>` changes it in `~/.config/manager/config.json`, and `mgr config get root` displays it.

```
mgr add project OuluBSD/BazaarCore
mgr add phase OuluBSD/BazaarCore "Foundation"
mgr add task OuluBSD/BazaarCore 1 "First task"
mgr list task OuluBSD/BazaarCore --status open,blocked --search build --group-by phase --verbose
AI_AGENT=1 mgr list task OuluBSD/BazaarCore --status open --raw --verbose
mgr roadmap add OuluBSD/BazaarCore 1.0.0
mgr roadmap link OuluBSD/BazaarCore 1.0.0 1
mgr roadmap show OuluBSD/BazaarCore 1.0.0
mgr set task OuluBSD/BazaarCore 1 1 status done
```

Versions have numeric major, minor-group and minor components. `roadmap list`, `show`, `link`, and `unlink` manage the checklist; its check marks reflect task status. Projects, phases, tasks and roadmap versions have separate JSON files. Existing `./mgr/projects` data and Markdown plans are not migrated automatically. Manager git commands operate on the configured root: `mgr git commit` stages all changes there and generates the commit message from the diff; `pull` and `push` pass extra arguments to git. A commit includes every project in the root, so concurrent agent updates are committed together. Names of stage, task, issue and thread records come from their titles; `git commit` messages list those names.

Build with `uppbuilder Manager` in BazaarCore.

Task lists hide `done` tasks by default and show sequence, status and title. `--all` includes completed tasks; `--verbose` (or `-v`) adds descriptions. Humans get a compact, colorized terminal list by default; setting `AI_AGENT` or `AGENT` selects raw JSON for agent-friendly parsing. Override with `--pretty`/`-p` or `--raw`/`-r`. `--status open,blocked` filters by comma-separated statuses, `--search <text>` searches title, description, details, instructions, result and status case-insensitively, and `--group-by phase` groups the pretty list. JSON stays a flat `tasks` array and includes `project` and filtered `count` metadata; verbose JSON includes `result` and `link_next_task`.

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
