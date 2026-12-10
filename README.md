# Worktree Cleaner

[![build](https://github.com/varnholt/worktree_cleaner/actions/workflows/build.yml/badge.svg)](https://github.com/varnholt/worktree_cleaner/actions/workflows/build.yml)

**Download:** [latest Windows build](https://github.com/varnholt/worktree_cleaner/releases/download/latest/worktree_cleaner-windows-x64.zip)
(rebuilt from every commit on `main`; all builds are on the [releases page](https://github.com/varnholt/worktree_cleaner/releases)).

A small Windows tool that finds every git worktree Claude Code and Codex left on your local drives, shows what each one
holds and how much space it takes, and removes the old ones that hold nothing worth keeping.

![Worktree Cleaner showing a list of worktrees with their size, idle time and state](docs/screenshot.png)

## What it shows

The window has a header with the totals, a sidebar with four views and the cleanup rules, an activity log at the bottom
and a status bar. Drag the dividers between the panes to resize them; hide the log with *Hide* and bring it back from the
status bar. Ctrl + mouse wheel (or Ctrl + plus, minus, 0) changes the text size. Pane sizes, zoom, the chosen view and
the cleanup rules are kept between runs in `%LOCALAPPDATA%\WorktreeCleaner\layout.ini`.

**Worktrees**: every worktree on every fixed drive, with the tool that made it, its repository, branch, how long it has
been idle, its size and what removing it would lose. Click a row to see its details on the right; double-click opens the
folder; right-click offers the folder actions and removal. Colors:

- green: old and safe; *Select old and safe* picks exactly these
- blue: safe, but used recently
- orange: holds work that exists nowhere else (staged files, commits on no other branch or remote, locked, git error)
- red: the last removal failed; the reason is in the row and the details

Besides real worktrees the list holds:

- records whose folder is gone (removing prunes the record)
- orphaned folders git no longer tracks, such as leftovers in `.claude/worktrees`
- leftover folders next to worktrees, in a folder that mostly holds worktrees: build outputs and empty folders count as
  safe, anything else as "check by hand" and is never selected automatically

Removal always asks first. When the selection holds work that exists nowhere else, the confirmation has to be ticked
before *Remove* is enabled. Rows disappear from the list once their removal succeeds.

**Disk space**: a list of repositories and caches by size above a treemap of the same: worktrees, repository stores
(`.git`) and tool caches, grouped by repository. Hovering an entry in one highlights it in the other. Click a worktree in
the treemap to select or unselect it for removal; right-click a list entry to select its old and safe worktrees.

**Repositories**: `git gc` and `git lfs prune` per repository or for all.

**Caches**: the uv, pip, npm and pre-commit caches with the commands that shrink them.

## How it decides

- *Made by Claude or Codex*: the worktree lies in `.claude/worktrees` or `.codex/worktrees`, its branch starts with
  `claude/`, `worktree-` or `codex/`, or a Claude Code or Codex session log mentions its path. Other worktrees are hidden
  unless *Show worktrees of other tools* is on.
- *Idle for*: the newest of the last commit, the last checkout or staging, and the newest file write in the folder.
- *Safe*: no staged files, no commits that only this worktree's branch contains, not locked. Edits never staged and
  untracked files do not count as work; removal drops them, and the confirmation lists how many.

Removing a worktree deletes its folder (including read-only files and paths beyond 260 characters; links inside are
removed without touching their targets) and drops git's record. A Claude or Codex branch is deleted too when all its
commits also exist on another branch or a remote; otherwise it is kept so those commits stay reachable.

## Build

Needs Visual Studio 2022 (17.10 or newer) or 2026 with the C++ workload, and CMake 3.28 or newer. Dear ImGui is
fetched at configure time.

```
cmake -S . -B build -A x64
cmake --build build --config Release
```

The program is `build/Release/worktree_cleaner.exe`.
