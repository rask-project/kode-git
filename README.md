# Kode Git

Git in [Kode](https://rask-project.github.io/kode/): who changed each line,
the changed lines in the gutter, the files' status in the tree, a Git page
to stage and commit, branches, worktrees, stashes and history, comparisons
side by side, conflicts resolved in the file or in a merge editor, and the
branch in the status bar. It runs your own `git`, here or on a host (an
`ssh://` folder).

![Kode with the Git page in the sidebar and a file's blame beside its lines](docs/images/overview.png)

**[The guide](docs/GUIDE.md)** tells everything it does and how to use it.

## Installing

A Kode with plugin SDK 1.7 (the release after 1.5.0 beta 6) and `git` on your PATH. In
Kode, **Settings > Plugins**, then **Install** beside Git under Available.
Or download the zip from the
[releases](https://github.com/rask-project/kode-git/releases) and use
**Install from File** there.

## What it does

- **Blame** — after the caret's line, who changed it, when and why; View >
  Toggle File Blame (⌃⌥⌘B) for a column of authors and dates (Escape hides
  it); a commit's
  tip over each label: what it changed in the line, Show Commit, Line
  History, Previous Revision, a link to the line on GitHub, GitLab or
  Bitbucket.
  ![Blame](docs/images/blame.png)
- **Changed lines** in the gutter as you type; a click shows the lines as
  they were, with Revert and Stage for that change alone; ⌥F5 / ⌥⇧F5
  between them; Stage Selected Lines.
- **The tree**: each changed file's letter and color, ignored files dimmed.
- **The Git page** (⌘2): stage, unstage and discard by file or by group;
  commit (the summary's length counted against 50; Amend, Sign Off); fetch, pull, push and sync; each file's diff a
  click away.
  ![Staging and committing](docs/images/stage-and-commit.gif)
- **Branches**: switch (Stash and Switch when changes are in the way),
  create, merge into current, rebase onto, compare with current, set
  upstream, rename, delete; pull or push one without switching to it.
- **Worktrees**: open each in a window, create from any branch or commit,
  switch branch, move, update from its base, merge or squash into its base,
  sync, open in a terminal, lock, remove (with its branch), prune, repair.
- **Stashes** and **History** (the repository's or the file's, filtered by
  message, author or path; a commit's files and diffs; cherry-pick, revert, a
  branch from any commit), **Line History** for the selected lines.
  ![History](docs/images/history.png)
- **Comparisons** side by side or inline: Compare with HEAD, with Index,
  With… any branch, tag or commit.
- **Conflicts**: a bar while a merge, rebase, cherry-pick or revert is
  stopped (Continue, Skip, Abort); each conflict tinted in the file with
  Accept Current / Incoming / Both and Compare Changes above it (and in the
  right-click menu inside it), marked in the gutter and the minimap, Accept
  All, Mark as Resolved, their count in the status bar; **the merge editor**, incoming
  and current side by side over the result, Complete Merge writing and
  staging it.
  ![The merge editor](docs/images/merge-editor.gif)
- **The branch** in the status bar, ↑ ↓, and its menu.
- **Git Output**: every git command run, its output, failures in red.
- **Settings** for each of them (Settings > Plugins > Git).

## Building

Against Kode's plugin SDK (1.7): the `KodeSdk-<version>-macos-arm64.tar.xz` of a
Kode release (`tools/fetch-sdk.sh <folder>` downloads the newest that fits
the manifest's `sdk`, with `gh`), or a Kode build's `sdk/` folder.

```sh
cmake -B build -G Ninja -DCMAKE_PREFIX_PATH=/opt/Qt/6.12.0/macos -DCMAKE_BUILD_TYPE=Debug \
  -DKodeSdk_DIR="$(tools/fetch-sdk.sh build/sdk | tail -n 1)"
cmake --build build
ctest --test-dir build --output-on-failure
cmake --build build --target all_qmllint
cmake --build build --target package-plugin   # build/kode-plugin-<id>-<version>-macos-arm64.zip
```

## Running

```sh
/Applications/Kode.app/Contents/MacOS/Kode --plugin-folder "$PWD/build/plugin"
```

## Releasing

Set `version` in `kode-plugin.json`, then tag it (`git tag v0.1.0 && git
push origin v0.1.0`): `.github/workflows/release.yml` builds, tests and
publishes the zip and its SHA-256 on a GitHub Release.

## Layout

- `kode-plugin.json`: the manifest. It activates in a folder with a `.git`
  or on its commands; the service is `qml/Service.qml`, the status item
  `qml/BranchItem.qml`, the sidebar page `qml/GitPage.qml`.
- `qml/Service.qml`: the `Blamer`, its tip (`qml/BlameTip.qml`), the
  `Changes` and theirs (`qml/ChangeTip.qml`), the commands and the settings.
- `src/Git`: `git` run through the SDK's `Process` (`core.quotepath=off`,
  `--no-optional-locks`: reads never write the index; no prompts), its
  output and exit code to a callback.
- `src/Blamer`: blames the active document (again when saved, when Kode
  comes back to the front, when a setting changes) and gives Kode its
  labels (`DocumentRef.setLabels()`); a commit's details for the tip (its
  hunk at the line, `git show -U0`; the line's previous revision, `git
  blame hash^`; Show Commit, `Workspace.openText()`).
- `src/Changes`: the documents' changed lines (`git show :path`, then the
  SDK's `Diff::lines()` a moment after each edit) as gutter marks
  (`DocumentRef.setMarks()`); Revert (one undo step) and Stage (`git apply
  --cached`, with the index's lines around it as context: an index changed
  meanwhile refuses it); Stage Selected Lines (`src/Hunks`' `stagedText()`,
  written with `hash-object -w` and `update-index --cacheinfo`).
- `src/Options`: the settings, set by `qml/Service.qml`, read by the rest.
- `src/MergeEditor`: a conflicted file's text to Kode's merge editor
  (`Workspace.merge()`), the result written back (the open document, else
  the file) and staged.
- `src/Remotes`: fetch, pull, push and sync, one at a time per
  repository, for the page and the status bar alike (Kode's notification
  while one runs).
- `src/Branches`: the Git page's branches (`git for-each-ref`, parsed by
  `src/Refs`) and their actions: switch (stashing around it on request),
  create, rename, delete, merge, rebase; Compare with Current.
- `src/Worktrees`: the Git page's worktrees (`git worktree list
  --porcelain -z`, parsed by `src/Refs`), each one's `git status`, and
  their actions: open (`Workspace.openFolder()`), add, remove, lock,
  prune, repair; each branch's base, Update from Base, Merge and Squash
  into Base (then offering to remove it; Update from Base fetches the base
  first), Open in Terminal (here only).
- `src/Conflicts`: the active document's conflict blocks (`src/ConflictText`)
  tinted and their buttons (`DocumentRef.setActions()`), Accept and Accept
  All in one undo step, Compare Changes, Mark as Resolved (once git still
  lists the file as unmerged: save, then `git add`), each block's
  `LineMark::Conflict`, `atConflict` (the caret in a block:
  `Plugin.setContext()`, for the right-click menu's Accept commands), and
  `src/RepositoryState`'s operation as `resolvingConflicts` (a merge,
  rebase, cherry-pick or revert under way: `Plugin.setContext()`, for Edit's
  Resolve in Merge Editor);
  `src/Decorations` merges the bands (conflicts, the blame's selected
  commit) and the marks (conflicts, changes) of each source.
- `src/BranchStatus`: a folder's branch and its files' states (`git status
  --porcelain=v2 --branch -z --ignored`), the tree's through
  `Files::decorate()`; `git version` once per machine (older than 2.25: a
  warning).
- `src/Repository`: the Git page's model: the files by group (`src/Groups`),
  stage, unstage, discard and commit, paths on stdin; a file's diff
  (`cat-file blob`, `Workspace.compare()`).
- `src/Events`: what changed (a change staged here; the terminal's add,
  commit, checkout: each repository shown is watched, its git folder and
  `logs/HEAD`, the SDK's `FileWatch`), for the rest to read again;
  `headChanged()` only when HEAD's commit moved.
- `src/Blame`, `src/Groups`, `src/Hunks`, `src/Refs`, `src/Status`: the parsers, marks
  and patches and the labels' text, colors and links, pure functions the
  tests reach (`git_core`).
- `tests/tst_git.cpp`: their tests.
- `docs/GUIDE.md`: the user's guide; `docs/images/`, its images, taken as
  `docs/SCREENSHOTS.md` says (`tools/screenshots/demo_repo.py`: the demo
  repository's history).
- `tools/fetch-sdk.sh`: Kode's SDK from its releases.
- `.github/workflows/`: `ci.yml` (build, tests, qmllint, the zip as an
  artifact) and `release.yml` (a `v*` tag: the zip on a GitHub Release).
