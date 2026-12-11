# PageCtrlCheck Package Guide

**Parent Assembly**: `OuluBSD/BazaarCore`
**Namespace**: `Upp`
**Dependencies**: `CtrlLib` (Ctrl/Ext comes attached through it)

Checks the Ctrl/Ext extras (attached to CtrlLib): PageCtrl page management (add, insert,
find, select, remove, clear) and ChatCtrl message handling. Exits 1 when any
check fails. Needs a display; CI runs it under xvfb-run on Linux.
