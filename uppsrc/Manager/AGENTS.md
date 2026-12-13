# Manager package

Manager is a U++ console application for project plans. Read `README.md` for command examples and the root `AGENTS.md` for BazaarCore rules. The Plans repository has additional instructions for planning work.

## Build and configuration

Build from the BazaarCore checkout with UppBuilder:

```sh
uppbuilder Manager
install -m 755 bin/Manager ~/bin/mgr
```

The install step updates the user's `mgr` executable; use the build output directly if installation is not needed. Run `mgr --help` for the CLI. The default data root is `~/Plans`, configurable with `mgr config get root` and `mgr config set root <path>`. Settings are stored in `~/.config/manager/config.json`. Check the root before changing data; changing it affects the user's Manager configuration.

When planning work for another repository, include the intended Plans checkout among the agent's repository or workspace roots when the environment supports it. If adding a root is unavailable, report the limitation and use the checkout through available access.

## Data model and planning

Project identity is a case-preserving `<organization>/<project>` pair, with `personal` for personal projects. Keep path components validated and preserve existing JSON data. Projects live at `<root>/<organization>/<project>/`; their project record, phases, tasks and roadmap versions have separate JSON files. Tasks belong to phases, and phase and task sequence numbers are scoped to each project.

Before planning, inspect existing project context, phases, tasks and roadmap. Record shared context at project level, organize work into meaningful phases, and give tasks actionable instructions and expected outcomes. Preserve instructions, results and status when updating existing records. Record the outcome and relevant verification in the task result when work is completed.

Consider version planning alongside phases and tasks. A roadmap version has numeric `major.minor-group.minor` components and can link existing task sequence numbers. Its checklist displays a task as complete when its status is `done`; `[?]` denotes a missing linked task. Roadmap links provide bookkeeping without release or dependency automation. Avoid inventing version commitments when assignments are uncertain.

## Implementation and existing data

`main.cpp` contains the global `CONSOLE_APP_MAIN` and dispatches CLI commands. `Config` handles configuration, `Task` defines JSON records, `Store` handles project persistence, `Commands` implements project/phase/task commands, and `Roadmap` handles version checklists. Keep CLI help and documentation in sync with changes and maintain safe path validation.

Do not implicitly migrate or delete legacy data. The old `Manager/2-plan` plans may contain shared context and completion information in task files, separate files or JSONL records; account for these when migrating. `mgr git commit` stages all changes in the configured root and generates the commit message from the diff; `mgr git pull` and `mgr git push` run there too. A commit includes every project in the root, including concurrent updates from other agents, so commit when a work step is complete. Inspect `mgr config get root` before committing.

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

Task lists default to concise output and omit tasks with status `done`. Use `mgr list task <project> [phase] --all` to include them and `--verbose` to show task descriptions. Set `AI_AGENT=1` or `AGENT=1` for raw JSON output; `--raw`/`-r` and `--pretty`/`-p` override the output mode. Raw JSON omits long text fields unless `--verbose` is set. Pretty mode uses ANSI color only when output is a terminal and `NO_COLOR` is unset. `*` as the optional phase selector lists all phases for one project.
