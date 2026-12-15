# Manager package

Manager is a U++ console application for project plans. Read `README.md` for command examples and the root `AGENTS.md` for BazaarCore rules. The Plans repository has additional instructions for planning work.

## Build and configuration

Build from the BazaarCore checkout with UppBuilder:

```sh
uppbuilder Manager
install -m 755 bin/Manager ~/bin/mgr
```

The install step updates the user's `mgr` executable; use the build output directly if installation is not needed. Run `mgr --help` for the CLI. Defaults are `~/Plans` (private) and `~/OuluBSD/Plans` (public); inspect and configure them with `mgr config get roots` and `mgr config set root private|public <path>`. The old `mgr config set root <path>` form aliases the private root. Settings are stored in `~/.config/manager/config.json`. Check both roots before changing them.

When planning work for another repository, include the intended Plans checkout among the agent's repository or workspace roots when the environment supports it. If adding a root is unavailable, report the limitation and use the checkout through available access.

## Data model and planning

### Mandatory planning before implementation

For every user-authorized implementation, create or update the plan in Manager before editing code or running target build/test commands. This rule applies even when the agent designed the plan. Every concrete code change must have an actionable task in its owning project first, with outcome, scope/acceptance criteria, target files where known, and verification steps. Store reusable decisions/conventions in project memory and reference them from task instructions. For cross-repository work, create an Orchestrator todo linked to each real target task; use dependencies and priority for sequencing and never duplicate target implementation tasks in Orchestrator. Only start implementation after these records are saved. A plan-only request is not permission to change code.

Task lists hide `done` by default. `--all` includes completed work, `--status open,blocked` filters statuses, `--search <text>` searches task fields and `--group-by phase` groups pretty output. `AI_AGENT=1` or `AGENT=1` selects JSON; `--raw`/`-r` and `--pretty`/`-p` override. JSON includes project and count metadata; verbose JSON includes description, details, instructions, result and `link_next_task`. Color is only emitted for terminals when `NO_COLOR` is unset.

Project identity is a case-preserving `<organization>/<project>` pair, with `personal` for personal projects. Visibility is explicit project metadata and never inferred from the organization: new projects default private, public must be explicitly set. Keep path components validated and preserve existing JSON data. Projects live at `<visibility-root>/<organization>/<project>/`; project records, phases, tasks, todos and roadmap versions have separate JSON files. Tasks belong to phases, and phase/task sequence numbers are scoped to each project.

Before planning, inspect existing project context, phases, tasks and roadmap. Record shared context at project level, organize work into meaningful phases, and give tasks actionable instructions and expected outcomes. Preserve instructions, results and status when updating existing records. Record the outcome and relevant verification in the task result when work is completed.

Consider version planning alongside phases and tasks. A roadmap version has numeric `major.minor-group.minor` components and can link existing task sequence numbers. Its checklist displays a task as complete when its status is `done`; `[?]` denotes a missing linked task. Roadmap links provide bookkeeping without release or dependency automation. Avoid inventing version commitments when assignments are uncertain.

## Implementation and existing data

`main.cpp` contains the global `CONSOLE_APP_MAIN` and dispatches CLI commands. `Config` handles root routing, `Task` defines project/task records, `Store` handles multi-root persistence, `Commands` implements project/phase/task commands, and `Todo` handles Orchestrator work queues. Keep CLI help and documentation in sync with changes and maintain safe path validation.

Do not implicitly migrate or delete legacy data. The old `Manager/2-plan` plans may contain shared context and completion information in task files, separate files or JSONL records; account for these when migrating. `mgr git commit/pull/push --visibility private|public` operate only on the selected root. A commit stages every change in that Plans repository, including concurrent agent updates; inspect its status before committing and review public-root changes before pushing.

## Project memory

Project memory stores named reusable text, such as architecture decisions and conventions, in JSON records under the project's `memory/` directory. Inspect existing names and relevant records before planning, and preserve useful context when updating records.

```sh
mgr memory list OuluBSD/BazaarCore
mgr memory get OuluBSD/BazaarCore "Build notes"
mgr memory add OuluBSD/BazaarCore "Build notes" "Shared project context"
mgr memory set OuluBSD/BazaarCore "Build notes" "Updated context"
mgr memory delete OuluBSD/BazaarCore "Build notes"
```

Substitute the actual project identifier, record name and text. Names are case-sensitive; quote names and text containing spaces. `add` requires a new name, `set` replaces an existing record's text, `get` prints the stored text exactly, and `delete` removes the record. Delete only when the task calls for removal. `Memory.cpp` implements these commands; keep their help and documentation in sync with behavior changes.

## Issues

Issues record project problems and work items separately from planned tasks. Create them with `mgr issue add`, inspect with `list` and `show`, update with `set`, and link relevant task sequence numbers and commit SHAs with `link`/`unlink`. Use the `references` field for memory names, files or other context. Closing an issue is a status change (`resolved`, `closed`); it does not update linked tasks. Keep issue numbers stable in references since they are the identity. `Issues.cpp` implements the commands.

## Thread handoffs

Run `mgr tutorial` for the planning and handoff workflow. Use named project threads to record ongoing agent context: `mgr thread add <project> <name>`, `list`, `show`, `get`, `set` and `delete` are documented in `mgr --help` and README. Update the relevant fields as work progresses and read the handoff before resuming. Record context files, next moves, completed work, task tree, blockers, decisions, verification, questions and references to shared memory as appropriate. `set` replaces one field. Threads do not claim tasks; update task status separately. Avoid simultaneous writers to the same thread.

## Orchestrator todos

Use `personal/Orchestrator` for private coordination and `OuluBSD/Orchestrator` for public coordination; Plans projects are reserved for work about their own Plans repositories. Todo items can contain custom text, a canonical `<org>/<repo>/<phase>/<task>` reference, or both. Dependencies may be local integer IDs or canonical `<org>/<repo>/<todo-id>` cross-project todo references. Multiple items may be active. Every dependency must be done before an open item is activated or selected by `mgr todo next`; smaller numeric priorities rank first, unnumbered items last, then ID. Private lists may depend on public or private projects; public lists may reference only projects explicitly marked public. If a target root/item is unavailable on one host, keep the reference and treat it as blocked; `todo validate` reports unresolved external dependencies. `list` and `next` share a persistent topological/priority order in `todos/order.json`; item JSON is authoritative, and changes to local or external dependency state invalidate/rebuild the cache. Cross-project cycles among available items are rejected. Append timestamped notes only to an active item by explicit ID. Public todo text, notes and references become public when pushed: never include secrets, private project details, paths or private task references.
