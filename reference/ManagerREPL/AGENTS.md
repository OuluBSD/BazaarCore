# ManagerREPL

Interactive console over the Manager CLI (`uppsrc/Manager`). Port of ai-upp
`reference/ManagerREPL`, rewritten: the old version used a manual tokenizer and a
`/`-prefixed command set, and had fallen behind the library.

Rules:
- No `/` command prefix. Every line is a Manager CLI command without the word `Manager`.
- Parse with `Upp::CParser` (`Tokenize`). Keep `/` inside tokens (paths such as `OuluBSD/BazaarCore`).
- Call the library `Cmd*` functions. Do not re-implement command logic here.
- Build only against BazaarCore and this repo; no dependency on ai-upp.
