# TuiTerminalGate

Interactive probe for the `TuiTerminal` seam (`uppsrc/CtrlCore/TuiTerminal.h`,
implemented by `TuiTermVT.cpp`). It exists because the seam's contract is about
what the *terminal* looks like afterwards, which no unit test can observe: a
process can only be judged to have restored raw mode by a human looking at the
console it left behind.

Build with the `TUI` flag (`mainconfig "" = "TUI"`), run from a real console.
Piping stdin or stdout makes `Start()` fail on purpose, and the probe says so
instead of pretending to have tested anything.

## What each run checks

| invocation  | exit path                        | pass condition |
|-------------|----------------------------------|----------------|
| (no args)   | 1 — `main()` returns, `atexit`   | keys echo as bytes, `q` leaves, shell prompt is sane |
| `--panic`   | 3 — `Panic()` / failed `ASSERT`  | panic text is readable on the normal screen |
| `--crash`   | 5b — unhandled exception filter  | crash dialog appears over a restored terminal |
| `--sigint`  | 4 — POSIX fatal signal           | same, POSIX only |
| `--sigterm` | 4 — POSIX fatal signal           | same, POSIX only |

Windows Ctrl+Break exercises exit path 5a (`SetConsoleCtrlHandler`). Ctrl+C
deliberately does not: `ENABLE_PROCESSED_INPUT` is off, so it must arrive as an
ordinary `03` byte in the key log. A Ctrl+C that terminates the process is a
failure of the input mode setup, not of the ctrl handler.

`SIGKILL` and task-manager kills cannot be caught; `reset` is the recourse.

## Reading the output

Everything printed while raw goes to the alternate screen and is destroyed by
the leave sequence — that is the feature under test. The probe therefore keeps a
transcript in memory and prints it to the normal screen after `Stop()`, so the
run leaves something readable and pasteable behind.
