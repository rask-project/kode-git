# Kode Git

Git in [Kode](https://rask-project.github.io/kode/), by running the user's
`git` (here, or on a host for an ssh:// folder): who changed each line, as
GitLens, the changed lines in the gutter, the files' status in the tree and
the window's branch in the status bar; commits, worktrees and history to
come. Kode's `docs/GIT.md` is the plan, its
stages marked as done.

- **Line blame**: after the caret's line, who changed it, when and why
  ("You, 3 days ago • Fix the parser"); "Uncommitted changes" for lines
  edited since. View > Toggle Line Blame; on by default.
- **File blame**: View > Toggle File Blame (⌃⌥⌘B), a column beside the line
  numbers with each line's date and author, a bar colored by age.
- **The commit**: over a label, its author, date, whole message, hash (a
  click copies it) and its page on GitHub, GitLab or Bitbucket.
- **Changed lines** in the gutter, against the index as you type: added
  (green), changed (blue), removed (a red mark between lines). A click on a
  mark shows the index's lines, with Revert and Stage (that change alone);
  Navigate > Next/Previous Change (⌥F5, ⌥⇧F5). Stage File, in the editor's
  right-click menu, stages the whole file as edited (unsaved lines too).
  Compare with HEAD, Compare with Index and Compare With… (a branch, tag or
  commit), there too, show the document as edited beside git's version in
  Kode's side-by-side view, the changed words marked.
- **The Git page** (the sidebar's Git, beside Files, in a repository only; ⌘2; the files changed counted on its button): Commit… (the
  message in a native sheet: Return breaks the line, ⌘↩ commits; with
  nothing staged it offers Commit All), Amend and Sign Off in its menu; the changed files by group (Merge Changes,
  Staged, Changes, Untracked), each staged (+), unstaged (−) or discarded
  (asked; an untracked file goes to the Trash), on its own or by group; a
  click opens its diff in Kode's side-by-side view (staged: HEAD against
  the index; not staged: the index against the work tree; ⌥F5 between
  changes), Open File beside it; an untracked or conflicted file opens as
  it is.
  Fetch, Pull (fast-forward only, or rebasing: a setting), Push (Publish Branch without an
  upstream) and Sync (pull, then push) in its menu, shown in the status
  bar while they run; what is to pull and push under the Commit button,
  with ↓ and ↑. A remote's username, password or passphrase is asked by
  Kode in a sheet.
  Then the branches: the current one first, each against its upstream
  (↑ ↓), the remotes' under their title; a click switches to one, + makes
  a new one, a right click: Switch, New Branch From…, Set Upstream…, Rename…,
  Delete…, Merge into Current, Rebase Current onto… (asked), Compare with
  Current (the files that differ, listed above the branches, each one's
  diff a click away). A switch with changes in the way offers Stash and
  Switch (stashed, new files included, and brought back on the branch).
  Then the worktrees: each one's folder and branch, changes and
  ↑ ↓, the main one and the window's marked; a click opens one in its own
  window, + makes one (a sheet: a new branch from HEAD, a branch or a
  commit, or an existing one, a remote's tracked by a new local branch; its
  folder, beside the repository in `<repository>-worktrees/` until typed;
  opened in a new window or not), a right click: Open in This Window,
  Compare Document with This Worktree (the window's document against the
  same file there), Switch Branch ▸, Move… (its windows follow), Update
  from its base (merged, or rebased onto: a setting), Merge into its base
  (where the base is checked out), Set Base… (kept in git's config,
  `branch.<name>.kodeBase`; set when a worktree makes its branch), Sync,
  Pull, Push (Publish Branch without an upstream), Reveal in
  Finder, Copy Path, Lock…, Remove… (its windows closed first, unsaved
  documents asked about); Sync All (each worktree with an upstream and no
  changes, one after another, then a summary), Prune Missing and Repair in the
  title's menu.
- **History** (the Git page's last section, read while open): the
  repository's commits, or the file in view's (the title's toggle,
  followed through renames), 50 at a time (Show More); a filter by message,
  or by author with "@name"; a click opens a commit (its message and files;
  a file's click shows its diff against the commit's parent); a right click:
  Copy Hash, Open File at This Revision (read-only), Compare with Current,
  Create Branch Here…, Checkout (Detached)…, Cherry-Pick, Revert Commit.
- **A merge, rebase, cherry-pick or revert stopped midway** (conflicts):
  a bar on top of the Git page says what ("Rebasing topic onto a1b2c3d",
  "3 of 7") and the files with conflicts left; Continue once none is left
  (git's prepared message kept), Skip, Abort (asked); the status bar's
  branch shows it too (`MERGING`, `REBASING 3/7`), a click on it Continue,
  Skip, Abort.
- **Conflicts in place**: each block git left in the active document
  tinted (current green, incoming blue, markers and a diff3 base grey),
  Accept Current / Incoming / Both Changes and Merge Editor as links on
  its first line;
  Edit > Accept Current / Incoming / Both Changes on the block at the
  caret (one undo step), Navigate > Next / Previous Conflict (round the
  end). Staging the file (the Git page's Merge Changes) marks it resolved;
  a file one side deleted is kept (+) or deleted (the trash).
- **The merge editor** (Kode's: a conflicted file's Resolve in Merge Editor,
  from its row in Merge Changes, its blocks' links or the Edit menu): incoming
  and current side by side, each conflict's Accept above it in either (both:
  current first, Incoming First to swap), the result under them, editable,
  each conflict tinted by its state; Accept All, Next/Previous Conflict;
  Complete Merge (asked while conflicts are left) writes the result and
  stages it. A setting opens conflicted files there at once.
- **Settings** (Settings > Plugins > Git): line blame and its text
  (`${author}`, `${ago}`, `${date}`, `${summary}`, `${hash}`), dates relative
  or absolute, whitespace ignored; gutter marks; the tree's letters and
  ignored files dimmed; fetching every N minutes (never by default);
  confirming before discarding; pull and Update from base by merge or
  rebase; new worktrees' folder; the conflicts' links; the merge editor
  first.
- **Stashes** (a section of the Git page): each by message, branch and
  age; a click shows its changes (a patch, read-only); a right click:
  Apply, Pop, Drop… (asked); + stashes the changes with a message, new
  files included or not; also Stash… and Pop Latest Stash in the Commit
  Options menu (⋯).
- **Git Output** (a bottom panel page; the Commit Options menu's Show Git
  Output): every git command the plugin ran, as typed, its folder, time
  and output (the last 500, each output cut short), failures in red.
- **Line History**: the commits that changed the selected lines (`git log
  -L`), from the editor's right-click menu or a blame tip's link, on the
  Git page's History section.
- **The tree**: each changed file's letter and color (M modified, A added,
  U untracked, R renamed, D deleted, ! conflicted), a dot on the folders
  above them, ignored files dimmed.
- **The branch** in the status bar: its name (the commit when detached), a
  dot while the work tree has changes, ↑ ahead and ↓ behind its upstream;
  a click: the local branches (switch to one), New Branch…, Worktrees ▸
  (each one, to open; New Worktree…), Fetch, Pull, Push, Sync. In a
  worktree that is not the repository's main one, its name first.

Blame runs on the document's text as edited (`git blame --contents -`),
ignoring whitespace (a setting) and the revisions in
`.git-blame-ignore-revs`; documents over 20 000 lines are not blamed.

## Building

Against Kode's plugin SDK (1.6): the `KodeSdk-<version>-macos-arm64.tar.xz` of a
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
  labels (`DocumentRef.setLabels()`); a commit's details for the tip.
- `src/Changes`: the documents' changed lines (`git show :path`, then the
  SDK's `Diff::lines()` a moment after each edit) as gutter marks
  (`DocumentRef.setMarks()`); Revert (one undo step) and Stage (`git apply
  --cached`, with the index's lines around it as context: an index changed
  meanwhile refuses it).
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
  prune, repair; each branch's base, Update from Base, Merge into Base.
- `src/BranchStatus`: a folder's branch and its files' states (`git status
  --porcelain=v2 --branch -z --ignored`), the tree's through
  `Files::decorate()`.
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
- `tools/fetch-sdk.sh`: Kode's SDK from its releases.
- `.github/workflows/`: `ci.yml` (build, tests, qmllint, the zip as an
  artifact) and `release.yml` (a `v*` tag: the zip on a GitHub Release).
