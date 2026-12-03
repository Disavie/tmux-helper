# tmux session manager

An ncurses-powered TUI for managing tmux sessions.

> **Status:** early work in progress. It's pretty lame right now, but it's getting there.

## Features

- Lists tmux sessions, sorted by recent activity (`*` marks attached sessions)
- Shows details for a session: name, window count, path, creation time and last activity
- Attaches to a session, or switches to it if you're already inside tmux
- Keyboard and mouse navigation
- "New Session" form (in progress)

## Layout

```
+-- Active tmux Sessions --+------ New Session -------+
| *work                    | session name:            |
|  dotfiles                | session path:            |
|                          |                          |
+------ Session Info ------+ [ ] autosave on detach?  |
| session name:            | [ ] start a git repo?    |
| active windows:          | [ ] include build ...    |
| session path:            |                          |
| created on:              |                          |
| last active:             |             [LETS GO]    |
+--------------------------+--------------------------+
```

## Requirements

- A C compiler (`gcc` or `clang`)
- ncurses development headers
- `tmux`

## Build and run


`./build.sh`

## Controls

| Input | Action |
|---|---|
| `Tab` | Switch between the session list and the new session form |
| `j` / `k` | Move down / up in the session list |
| `Enter` | Open the selected session, or move to the next form field |
| `Space` | Toggle a checkbox in the form |
| `Backspace` | Delete a character in a text field |
| Left click | Select a window or item |
| `Ctrl-D` | Set the exit action to detach (runs when you quit with `q` or `Ctrl-C`) |
| `q` / `Ctrl-C` | Quit |

## TODO

### High priority

- [ ] Make the session list scrollable (handle more than `LINES/2` entries)

### Session management

- [ ] Rename sessions
- [ ] Delete sessions

### New project session

- [ ] Optionally start a git repo
- [ ] Optionally include a `.gitignore`
- [ ] Optionally include a default build script
- [ ] Autosave session on detach

### Later

- [ ] Add or integrate tools to save and restore sessions across reboots

### Known issues
- [ ] Can't deal with ^ character being in a session name


(readme courtesy of some llm cuz i dont want to write all that^)
