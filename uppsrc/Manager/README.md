# Manager

Manager stores project plans as JSON under `<root>/<organization>/<project>/`. Use `personal` for personal projects. The default root is `~/Plans`; `mgr config set root <path>` changes it in `~/.config/manager/config.json`, and `mgr config get root` displays it.

```
mgr add project OuluBSD/BazaarCore
mgr add phase OuluBSD/BazaarCore "Foundation"
mgr add task OuluBSD/BazaarCore 1 "First task"
mgr list task OuluBSD/BazaarCore
mgr list task OuluBSD/BazaarCore --all --verbose
AI_AGENT=1 mgr list task OuluBSD/BazaarCore
mgr roadmap add OuluBSD/BazaarCore 1.0.0
mgr roadmap link OuluBSD/BazaarCore 1.0.0 1
mgr roadmap show OuluBSD/BazaarCore 1.0.0
mgr set task OuluBSD/BazaarCore 1 1 status done
```

Versions have numeric major, minor-group and minor components. `roadmap list`, `show`, `link`, and `unlink` manage the checklist; its check marks reflect task status. Projects, phases, tasks and roadmap versions have separate JSON files. Existing `./mgr/projects` data and Markdown plans are not migrated automatically. Manager git commands operate on the configured root: `mgr git commit` stages all changes there and generates the commit message from the diff; `pull` and `push` pass extra arguments to git. A commit includes every project in the root, so concurrent agent updates are committed together. Names of stage, task, issue and thread records come from their titles; `git commit` messages list those names.

Task lists hide `done` tasks by default and show only sequence, status and title. `--all` includes completed tasks; `--verbose` (or `-v`) adds descriptions. Humans get a compact, colorized terminal list by default; setting `AI_AGENT` or `AGENT` selects raw JSON for agent-friendly parsing. Override with `--pretty`/`-p` or `--raw`/`-r`. Raw JSON omits long text fields unless `--verbose` is set. Use `--all` to include completed items in either format.

Build with `uppbuilder Manager` in BazaarCore.

## Memory (project and personal)

Named text records store reusable context as JSON in two scopes: project memory under `<root>/<org>/<project>/memory/` and personal memory under `<root>/user-memory/` (target name `personal`). Names are case-sensitive and may contain spaces; quote names and text in the shell. `add` requires a new name, `set` replaces an existing record, and `get` prints the stored text exactly. Older `{name,text}` records load unchanged.

```sh
mgr memory add OuluBSD/BazaarCore "Build notes" "Shared project context"
mgr memory list personal
mgr memory get OuluBSD/BazaarCore "Build notes"
mgr memory set OuluBSD/BazaarCore "Build notes" "Updated context"
mgr memory delete OuluBSD/BazaarCore "Build notes"
mgr memory search OuluBSD/BazaarCore broker --topic infra
```

### Protected records

Every writer (CLI, ManagerApp, SweAgentTui, agent tools) goes through one guarded write path. `protect` adds a minimum edit interval and/or a questionnaire whose answers must all be correct; the rules bind humans and agents alike, and changing the protection is itself a guarded edit. A wrong answer extends a penalty window (at least 300 s). `delete` stays unguarded so a poisoned record can always be erased fast; git history is the audit trail.

```sh
mgr memory protect OuluBSD/BazaarCore "Conventions" 3600
mgr memory protect OuluBSD/BazaarCore "Conventions" ask "Which release?" "v2"
mgr memory unprotect OuluBSD/BazaarCore "Conventions"
mgr memory replaceall personal "old clause" "new clause"          # preview
mgr memory replaceall personal "old clause" "new clause" --apply
mgr memory import ~/work/repo                                      # .sweagent/memory/*.md -> personal
```

Questionnaire answers are typed on stdin, one line per question (`Q1: ... > `); piping answers works too. Headless checks: `uppbuilder tests/MemoryStoreCheck && bin/MemoryStoreCheck`.

## Human-input records

Every human message is kept verbatim as its own record in `<root>/human-input/H0001.json`, not inside a project. A record can link to any number of projects, phases and tasks, and links are checked when they are written. Stored text reads back byte-for-byte; `add -` takes multi-line text from stdin.

```sh
mgr human add "Make the scroll bar usable." project:OuluBSD/BazaarCore task:OuluBSD/BazaarCore#12
printf 'Long message\nover lines\n' | mgr human add - phase:OuluBSD/BazaarCore#3
mgr human link H0001 project:OuluBSD/UppGeometry
mgr human list
mgr human show H0001
```

Record format: `{"id","created","text","links":[{"kind","ref"}]}`, where kind is `project` (`repo` is accepted), `phase` or `task`; refs are `org/repo` and `org/repo#seq`.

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
