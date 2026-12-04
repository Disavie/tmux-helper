# tmux Session Manager

A terminal UI for managing tmux sessions, written in C with ncurses.

> **Status:** Early work in progress. Session browsing and basic session creation are implemented; a few creation options and session-list improvements are still unfinished.

## Features

- Lists up to 64 tmux sessions, sorted by most recent activity. An asterisk (`*`) marks an attached session.
- Displays session details: name, window count, working directory, creation time, and last activity.
- Attaches to a session when running outside tmux, or switches the current tmux client when already inside tmux.
- Creates sessions with a configurable name and working directory. The form defaults to the current directory and its basename.
- Can use `fzf` to choose a directory for a new session.
- Can initialize a Git repository and create missing parent directories when creating a session.
- Supports renaming and deleting sessions.
- Supports keyboard input and mouse selection.

## Interface

```text
+-- Active tmux Sessions --+------ New Session -------+
| *work                    | session name:    work    |
|  dotfiles                | session path:    /home/...|
|                          |                           |
+--------------------------+ [x] attach on creation?   |
|        Session Info      | [x] start a git repo?     |
| session name:            | [x] create parent dirs?   |
| active windows:          | [ ] autosave on detach?   |
| session path:            | [ ] include build scripts?|
| created on:              |                           |
| last active:             |          [LETS GO]       |
+--------------------------+---------------------------+
```

The session list and new-session form are the two focusable panels. The Session Info panel updates to show details for the selected session.

## Requirements

- A C compiler, such as GCC or Clang
- ncurses development headers and libraries
- `tmux`

Optional:

- `fzf` for directory selection from the new-session form (`Ctrl-F`)
- `git` for the create-Git-repository option

## Build and run

From the project directory:

```sh
./build.sh
```

The program expects `tmux` to be available in your `PATH`.

## Controls

| Input | Action |
|---|---|
| `F1` | Focus the session list |
| `F2` | Focus the new-session form |
| `Tab` | Switch between the session list and new-session form |
| `j` / `k` | Move down / up in the session list, or between form options |
| `Ctrl-N` / `Ctrl-P` | Move down / up through selectable entries |
| `Enter` | Attach to or switch to the selected session; advance through form fields; activate **LETS GO** when selected |
| `Space` | Toggle the selected checkbox |
| `Ctrl-F` | Open `fzf` to choose a directory when the session-path field is selected |
| `Backspace` | Delete the previous character in a text field |
| `r` | Rename the selected session |
| `d` | Delete the selected session |
| `Ctrl-D` | Set the exit action to detach from the current tmux client when quitting |
| `q` | Quit when focus is not in a text field |
| `Ctrl-C` | Quit |
| Left click | Select a session or focus a panel |

In a text field, `j`, `k`, and `q` are entered as text. Use `Ctrl-N` and `Ctrl-P` to move between selectable entries instead.

## New-session options

The form supports the following options:

- **Attach on creation:** Attach to the new session after creating it. Enabled by default.
- **Start a Git repo:** Run `git init` in the selected session directory. Enabled by default.
- **Create parent directories:** Create missing parent directories for the selected path. Enabled by default.
- **Autosave on detach:** Displayed in the form, but not implemented yet.
- **Include build scripts:** Displayed in the form, but not implemented yet.

## TODO

- [ ] Make the session list scrollable when it contains more entries than fit in the panel.
- [ ] Remove the current 64-session limit.
- [ ] Implement autosaving sessions on detach.
- [ ] Implement the option to include build scripts.
- [ ] Add support for saving and restoring sessions across reboots.
- [ ] Improve handling of unusual characters in session names.

## Known limitation

The character `^` is currently used as the delimiter when parsing `tmux` session information. Avoid using it in session names; names containing it can break parsing.
