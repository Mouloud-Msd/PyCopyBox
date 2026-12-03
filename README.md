# PyCopyBox

**PyCopyBox** is an ultra-lightweight, pure-C X11 clipboard history manager for Linux. It tracks copied items in a 9-slot circular buffer and lets you paste any stored entry directly using global shortcuts.

## Architecture

PyCopyBox runs as a single event-driven C process (`poll()` on the X11 socket, zero busy-waiting, zero subprocesses):

- **Copy tracking (`XFixes`)**: Listens for `CLIPBOARD` ownership changes and fetches UTF-8 / `XA_STRING` text (including `INCR` large transfers) without polling or spawning helper processes.
- **Circular history (`src/history.c`)**: Stores up to 9 distinct clipboard entries (`Ctrl+Alt+1` through `Ctrl+Alt+9`), overwriting the oldest slot once full and ignoring consecutive duplicate copies.
- **Global hotkeys (`src/hotkeys.c`)**: Grabs `Ctrl+Alt+1..9` (and numpad `KP_1..9`) across `NumLock`/`CapsLock` states, matches by `KeyCode` (compatible with both QWERTY and AZERTY layouts), releases held modifiers, and triggers paste via `XTest`.
- **Selection serving (`src/clipboard_x11.c`)**: Serves `TARGETS`, `TIMESTAMP`, `UTF8_STRING`, `STRING`, `TEXT`, `text/plain`, and `text/plain;charset=utf-8` directly from the same event loop.

## Hotkeys

- **Ctrl+Alt+1** .. **Ctrl+Alt+9**: Paste slot 1..9 from clipboard history. Once 9 slots are filled, the 10th copy overwrites slot 1.

## Build & Run

Dependencies: `gcc`, `make`, `libx11-dev`, and runtime `libXfixes` / `libXtst`.

```bash
make
./pycopybox
```

### Options

```text
-p, --paste-mode MODE  Paste keystroke: shift-insert (default), ctrl-v, or ctrl-shift-v
-v, --verbose          Enable diagnostic logging
-h, --help             Show help message
```

## Tests

```bash
make test
```

## License

This project is licensed under the MIT License. See [LICENCE](LICENCE).
