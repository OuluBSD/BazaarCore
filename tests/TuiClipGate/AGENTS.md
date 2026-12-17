# TuiClipGate

Reference test probe verifying Phase 10/01 (`gate_clipboard`):
- Internal clipboard (Tier 1): in-process text, image, and custom format storage
- Win32 clipboard (Tier 2): integration when running under Windows
- POSIX OSC 52 (Tier 3):
  - OSC 52 write formatting (`\033]52;c;<base64>\007`)
  - 75 KB payload truncation limit with truncation logging
  - Tmux passthrough encapsulation
  - OSC 52 write suppression during bracketed paste echo
  - OSC 52 read capability detection (`UPP_TUI_OSC52_READ=1` / `SetTuiOsc52ReadMode`)
  - OSC 52 response parsing from terminal input stream (`WhenOsc`)
- `PasteClip` truthful format reporting per tier
- Bracketed paste file drop heuristic (`SetTuiPasteFileDropEnabled`)
- Intra-app drag and drop:
  - `Ctrl::DoDragAndDrop` with `LocalLoop`-based `TuiDnDLoop`
  - Target hit testing and terminal caret tracking
  - Data transfer via `PasteClip` (`dnd` mode)
  - Escape cancellation returning `DND_NONE`
  - Clean refusal of external/inter-app drag
