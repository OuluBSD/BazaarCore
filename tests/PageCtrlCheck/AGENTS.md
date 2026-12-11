# PageCtrlCheck Package Guide

**Parent Assembly**: `OuluBSD/BazaarCore`
**Namespace**: `Upp`
**Dependencies**: `CtrlLib`, `CtrlLib/Ext`

Checks the `CtrlLib/Ext` package: PageCtrl page management (add, insert,
find, select, remove, clear) and ChatCtrl message handling. Exits 1 when any
check fails. Needs a display; CI runs it under xvfb-run on Linux.
