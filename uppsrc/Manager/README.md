# Manager

Manager stores project plans as JSON under `<root>/<organization>/<project>/`. Use `personal` for personal projects. The default root is `~/SeppoPakonen/Plans`; `mgr config set root <path>` changes it in `~/.config/manager/config.json`, and `mgr config get root` displays it.

```
mgr add project OuluBSD/BazaarCore
mgr add phase OuluBSD/BazaarCore "Foundation"
mgr add task OuluBSD/BazaarCore 1 "First task"
mgr roadmap add OuluBSD/BazaarCore 1.0.0
mgr roadmap link OuluBSD/BazaarCore 1.0.0 1
mgr roadmap show OuluBSD/BazaarCore 1.0.0
mgr set task OuluBSD/BazaarCore 1 1 status done
```

Versions have numeric major, minor-group and minor components. `roadmap list`, `show`, `link`, and `unlink` manage the checklist; its check marks reflect task status. Projects, phases, tasks and roadmap versions have separate JSON files. Existing `./mgr/projects` data and Markdown plans are not migrated automatically. Use Git directly in the Plans repository; the old Manager git commands are disabled.

Build with `uppbuilder Manager` in BazaarCore.
