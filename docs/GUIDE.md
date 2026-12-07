# Kode Git — the guide

Everything the Git plugin does in [Kode](https://rask-project.github.io/kode/)
and how to use it. The plugin runs your own `git`, in the folder you have
open, here or on a host (an `ssh://` folder): what you see is what git says,
and anything you do in a terminal shows up in Kode as soon as you come back
to it.

![Kode with the Git page in the sidebar and a file's blame beside its lines](images/overview.png)

- [Installing](#installing)
- [A tour of the window](#a-tour-of-the-window)
- [Who changed each line (blame)](#who-changed-each-line-blame)
- [Changed lines in the gutter](#changed-lines-in-the-gutter)
- [The tree](#the-tree)
- [The Git page](#the-git-page)
  - [Staging and committing](#staging-and-committing)
  - [Fetch, pull and push](#fetch-pull-and-push)
  - [Branches](#branches)
  - [Worktrees](#worktrees)
  - [Stashes](#stashes)
  - [History](#history)
- [Comparing](#comparing)
- [A merge, rebase, cherry-pick or revert that stopped](#a-merge-rebase-cherry-pick-or-revert-that-stopped)
- [Conflicts in the file](#conflicts-in-the-file)
- [The merge editor](#the-merge-editor)
- [The branch in the status bar](#the-branch-in-the-status-bar)
- [Git Output](#git-output)
- [On a host](#on-a-host)
- [Commands and shortcuts](#commands-and-shortcuts)
- [Settings](#settings)
- [Questions](#questions)

## Installing

You need a Kode with plugin SDK 1.7 (the release after 1.5.0 beta 6) and `git` on your
PATH (Xcode's command-line tools have one; so does Homebrew's `git`).

1. In Kode, open **Settings > Plugins**.
2. Under **Available**, press **Install** beside **Git**. Kode downloads the
   release, checks its size and SHA-256 against the signed plugins index,
   and loads it.

Or download `kode-plugin-git-<version>-macos-arm64.zip` from the
[releases](https://github.com/rask-project/kode-git/releases) and use
**Install from File** in the same page.

The plugin wakes up in any folder inside a git repository (a `.git` above
it), or when you use one of its commands. Updates show in Settings > Plugins
as they are released.

## A tour of the window

Once a repository is open:

- the sidebar gains a **Git** page beside Files (⌘2, or click it), with the
  number of changed files on its button;
- the **tree** marks each changed file with a letter and a color;
- the **gutter** marks the lines you changed since the last commit;
- the caret's line ends with **who changed it**, faintly;
- the **status bar** shows the branch, ↑ commits to push, ↓ to pull;
- the bottom panel has a **Git Output** page, every git command the plugin
  ran.

## Who changed each line (blame)

![The file's blame beside its line numbers, the caret's line's author after it, and a commit's tip](images/blame.png)

**Line blame.** After the caret's line, in a faint color: who changed it,
when, and the commit's summary ("Ingrid Berg, 4 months ago • Aurora:
readings and the station's model"). Lines you edited and have not committed
say "Uncommitted changes". **View > Toggle Line Blame** turns it off and on;
its text and its dates are settings.

**File blame.** **View > Toggle File Blame** (⌃⌥⌘B) adds a column beside
the line numbers: each run of lines with its date and author, a bar colored
by age (the newest brightest). Toggle it again, or press **Escape** in the
editor, to hide it. While a commit's
tip is open, the column tints every line of that commit.

**The commit.** Rest the pointer on a blame label, or click it: a tip shows
the author, their email, the date, the whole message (selectable), what the
commit changed around that line (its removed lines red, added ones green)
and the short hash (a click copies the whole one). Its links:

- **Show Commit** — the whole commit (its files and patch) in a read-only
  document;
- **Line History** — the commits that changed the line (see History);
- **Previous Revision** — who changed the line before this commit, in the
  same tip; again for the one before, **Back** to return. "None before it"
  when the commit added the line;
- **Copy Link to the Line** and **Open Commit on the Web**, when the remote
  is on GitHub, GitLab or Bitbucket.

Blame follows the document as you type (it blames the text as edited, not
the file on disk), ignores whitespace changes (a setting) and the commits
listed in `.git-blame-ignore-revs`. In files over 20 000 lines only the
caret's line is blamed (the line blame, no column).

## Changed lines in the gutter

![A changed line's mark clicked: the line as it was, with Revert and Stage](images/changed-lines.png)

As you type, the gutter's left edge marks what differs from the index (what
you would commit): **green** for added lines, **blue** for changed ones, a
**red** mark between lines where lines were removed.

- **Click a mark** to see the lines as they were, with **Revert** (put them
  back, one undo step) and **Stage** (stage that change alone, even while
  the rest of the file stays unstaged). "2 of 5" counts the file's changes;
  its arrows show the previous and the next one in the same tip.
- **Navigate > Next Change / Previous Change** (⌥F5, ⌥⇧F5) go from one to
  the next, round the end.
- **Stage Selected Lines** in the editor's right-click menu stages only the
  changed lines you selected, the rest of each change left unstaged (a
  removal is staged when the line after it is selected).
- **Stage File** in the editor's right-click menu stages the whole document
  as it is in the editor, unsaved lines too.

## The tree

Each changed file gets a letter and a color in the Files page: **M**
modified, **A** added, **U** untracked, **R** renamed, **D** deleted,
**!** conflicted. A folder holding changes gets a dot. Ignored files
(`.gitignore`) are dimmed. Both are settings.

## The Git page

The sidebar's **Git** page (⌘2) is where most of the work happens. From the
top: the state bar when a merge or rebase stopped, **Commit…**, what there
is to push and pull, then the sections: **Merge Changes**, **Staged
Changes**, **Changes**, **Untracked**, **Branches**, **Worktrees**,
**Stashes** and **History**. Click a section's title to fold it.

### Staging and committing

![Staging the changes with +, then Commit…, a message and ⌘↩](images/stage-and-commit.gif)

- Hover a file for its buttons: **+** stages it, **−** unstages it, **↺**
  discards its changes (asked first; an untracked file goes to the Trash).
  Hover a section's title for the same on the whole group.
- **Click a file** to see its diff in the editor, side by side: a staged
  file against the last commit, an unstaged one against the index. ⌥F5 and
  ⌥⇧F5 go through its changes. **Open File** beside it opens the file
  itself. An untracked or conflicted file opens as it is.
- **Commit…** asks for the message in a sheet: the first line is the
  summary (its length shows under the field, orange past 50 characters,
  the characters beyond tinted), Return breaks the line, **⌘↩** commits. With nothing staged it
  offers **Commit All…** (stage everything, then commit).
- The **⋯** menu beside it (Commit Options): **Amend Last Commit**, **Sign
  Off**, **Stash…**, **Pop Latest Stash**, Fetch, Pull, Push, Sync, and
  **Show Git Output**.

If git refuses (a hook failed, no identity configured), its message shows
and your commit message is kept for the next try.

### Fetch, pull and push

In the Commit Options menu (⋯), or the status bar's branch menu:

- **Fetch** — the remote's new commits, its deleted branches pruned.
- **Pull** — fast-forward only by default; **Rebase** in the settings.
- **Push** — or **Publish Branch** when the branch has no upstream yet.
- **Sync** — pull, then push.

What there is to push (↑) and pull (↓) shows under the Commit button.
While one runs, the status bar says so. A remote asking for a username,
password or passphrase asks through Kode, in a sheet. A fetch every N
minutes is a setting (never, by default).

### Branches

![A branch's right-click menu: switch, merge, rebase, compare, new branch, upstream, rename, delete](images/branches.png)

The current branch first (with ↑ ↓ against its upstream), then the others,
then the remotes' under **Remote Branches**. A branch checked out in
another worktree says "worktree".

- **Click a branch** to switch to it. If your changes are in the way, Kode
  offers **Stash and Switch**: your changes (new files too) are stashed,
  the branch checked out, and the stash popped there.
- **+** on the title makes a new branch from the current commit.
- **Right-click** a branch:
  - **Switch to "…"**
  - **Merge "…" into Current**
  - **Rebase Current onto "…"…** (asked first)
  - **Compare with Current** — the files that differ, listed above the
    branches; click one for its diff, × closes the list
  - **New Branch From "…"…**
  - **Pull**, **Push** (or **Publish Branch**) — that branch, without
    switching to it (a pull only when it fast-forwards)
  - **Set Upstream…**, **Rename…**, **Delete…** (asked)

A remote branch's **Switch** makes a local branch that tracks it. A branch
checked out in another worktree offers **Open Its Worktree** instead of
Switch (a click opens it too).

### Worktrees

![A worktree's right-click menu: open, compare, switch branch, move, update from its base, merge into it, sync, reveal, lock, remove](images/worktrees.png)

A worktree is another folder checked out from the same repository, on its
own branch: two branches at once, without stashing. The section lists them
all, each with its folder, branch, changes and ↑ ↓; the main one and the
one this window shows are marked.

- **Click one** to open it in its own window.
- **+** makes one: a new branch (from HEAD, a branch or a commit) or an
  existing one; a remote branch makes a local one that tracks it. Its
  folder goes beside the repository, in `<repository>-worktrees/`, unless
  you type another (or set one in the settings). Open it in a new window,
  or not.
- **Right-click** one:
  - **Open in New Window**, **Open in This Window**
  - **Compare Document with This Worktree** — the document in view against
    the same file in that worktree
  - **Switch Branch ▸**, **Move…** (its windows follow)
  - **Update from "base"** — bring its base branch in (merge, or rebase: a
    setting); a base with an upstream is fetched and fast-forwarded first,
    so the remote's commits come along (if it cannot move — offline,
    diverged — the base as it is here; Git Output says why)
  - **Merge into "base"**, **Squash into "base"** — merge its branch into
    the base (or its changes as one commit), in the worktree where the
    base is checked out; then Kode offers to remove the worktree, with its
    branch or not
  - **Set Base…** — the branch it was made from is its base; change it
    here (kept in git's config as `branch.<name>.kodeBase`)
  - **Sync**, **Pull**, **Push** (or **Publish Branch**)
  - **Reveal in Finder**, **Open in Terminal** (Konsoll, else Terminal;
    neither on a host), **Copy Path**
  - **Lock…**, **Remove…** (its windows close first; unsaved documents are
    asked about), with its branch too (**Remove with Its Branch**: deleted
    only when merged)
- The title's menu: **Sync All** (each worktree with an upstream and no
  changes, one after another, then a summary), **Prune Missing**,
  **Repair**.

Conflicts while updating a worktree you don't have open offer to open it.

### Stashes

Each stash with its message, branch and age. **Click** one to see its
changes (a patch, read-only). **Right-click**: **Apply**, **Pop**, **Drop…**
(asked). **+** on the title stashes your changes with a message, new files
included or not.

### History

![The History section: a commit opened, its files, one file's diff in the editor](images/history.png)

The repository's commits, newest first, 50 at a time (**Show More**), with
their branches and tags. The title's toggle shows only the commits of the
file in view, followed through renames. The field filters by message, by
author with `@name`, or by path with `/path` (a file or a folder, from the
repository's top).

- **Click a commit** for its message and files; click a file for its diff
  against the commit's parent.
- **Right-click**: **Copy Hash**, **Open File at This Revision** (read-only),
  **Compare with Current**, **Create Branch Here…**, **Checkout
  (Detached)…**, **Cherry-Pick**, **Revert Commit**, **Open Commit on the
  Web**.

**Line History**: select some lines and choose **Line History** in the
editor's right-click menu (or the link in a blame tip): the History section
shows the commits that changed those lines (`git log -L`).

## Comparing

![A file's changes side by side: the index on the left, the work tree on the right, the changed words marked](images/compare.png)

Comparisons open in the editor, side by side and read-only, the lines
facing each other and the changed words inside a line marked. The bar's
button switches to one column (removed lines before added ones). ⌥F5 /
⌥⇧F5 go through the changes; × closes it.

From the editor's right-click menu:

- **Compare with HEAD** — the document as edited against the last commit;
- **Compare with Index** — against what is staged;
- **Compare With…** — against any branch, tag or commit.

The Git page's files, History's files and Compare with Current open the
same view.

## A merge, rebase, cherry-pick or revert that stopped

When one of them stops on conflicts, a bar on top of the Git page says what
is going on ("Merging feature/wind-gusts into main", "Rebasing topic onto
a1b2c3d, 3 of 7") and how many files still have conflicts. **Continue**
once none is left (git's prepared message is kept), **Skip**, or **Abort**
(asked). The status bar's branch says it too (`MERGING`, `REBASING 3/7`);
a click on it offers the same.

The conflicted files are listed under **Merge Changes**. Resolve each one in
the file or in the merge editor, then stage it (**+**, or **Mark as
Resolved** in the file) to mark it resolved. Staging a file that still has
conflict markers asks first (**Stage Anyway**). A file one side deleted
offers **+** (keep it) or the trash (delete it). Their letter (**!**) also
shows in a split's documents pop-up and, in red, in the **⌃Tab** switcher.

## Conflicts in the file

![A conflict in the editor: current green, incoming blue, and its buttons above it](images/conflicts.png)

In the editor, each block git left is tinted: **current** (yours, HEAD)
green, **incoming** blue, the markers and a diff3 base grey. Above each one:
**Accept Current Change**, **Accept Incoming Change**, **Accept Both
Changes**, **Compare Changes** (the two sides of that block side by side)
and **Merge Editor**. Each block is also marked in red from its first marker
to its last, in the gutter and in the minimap.

The editor's right-click menu offers Accept Current / Incoming / Both
Changes while the caret is inside a block, each acting on that block in one
undo step; **Accept All** is in the merge editor's bar. **Edit > Resolve in
Merge Editor** shows while a merge, rebase, cherry-pick or revert is under
way. **Navigate > Next Conflict /
Previous Conflict** (⌥F8, ⌥⇧F8) go from block to block, round the end; the
status bar counts the document's blocks ("2 conflicts"), a click goes to the
next.

Once the last block is gone, **Mark as Resolved** shows above the file's
first line: it saves the document and stages it.

## The merge editor

![The merge editor: accepting incoming, then current, Complete Merge, Continue](images/merge-editor.gif)

For a file with conflicts, Kode's merge editor shows **incoming** and
**current** side by side, the lines facing each other, and the **result**
under them.

- Open it from the file's row in **Merge Changes** (the merge button), a
  block's **Merge Editor** button, or **Edit > Resolve in Merge Editor**
  (shown while a merge, rebase, cherry-pick or revert is under way). A
  setting opens conflicted files there directly.
- Each conflict has **Accept Incoming** and **Accept Current** above it, in
  its side. Accepting one, then the other, takes both, current first;
  **Incoming First** in the result swaps them; **Reset** puts the conflict
  back.
- The result is editable: type in it as in any document. Each conflict is
  tinted by its state (unresolved, current, incoming, both, edited by hand),
  and undo counts.
- The bar: how many conflicts are left, the arrows (⌥F5, ⌥⇧F5) between
  them, **Show Base** (when git wrote diff3 markers: `git config
  merge.conflictStyle diff3`), **Accept All** (All Current, All Incoming,
  All Both, Reset All), and **Complete Merge**.
- **Complete Merge** writes the result into the file (the open document if
  it is open) and stages it. With conflicts left it asks first; their
  markers stay in the file.

![The merge editor](images/merge-editor.png)

## The branch in the status bar

At the status bar's right: the branch (the commit when detached), a dot
while there are changes, ↑ commits to push and ↓ to pull. In a worktree
that is not the main one, its name comes first. Click it for the local
branches (switch to one), **New Branch…**, **Worktrees ▸** (open one, or
**New Worktree…**), **Fetch**, **Pull**, **Push** and **Sync**. During a
merge or rebase it shows the state and offers Continue, Skip and Abort.

A warning sign beside it means the host's git is older than 2.25, the
oldest the plugin is tested with: some commands may fail.

## Git Output

The bottom panel's **Git Output** page (or Commit Options > **Show Git
Output**): every git command the plugin ran, as you would type it, its
folder, time and output, failures in red. The last 500 are kept, each
output cut short. Useful when something does not do what you expected.

## On a host

Open a folder on a host (**File > Connect to Server…**, ⇧⌘K) and the plugin
works the same: git runs there, through Kode's agent, with the host's git
and configuration. A remote's prompts (username, password, passphrase)
still come to you in Kode. Git messages in another language are fine: the
plugin never reads git's words to decide what happened.

## Commands and shortcuts

| Command | Where | Shortcut |
|---|---|---|
| Toggle File Blame | View | ⌃⌥⌘B |
| Toggle Line Blame | View | |
| Next / Previous Change | Navigate | ⌥F5 / ⌥⇧F5 |
| Stage Selected Lines | editor's right-click menu | |
| Stage File | editor's right-click menu | |
| Line History | editor's right-click menu | |
| Compare with HEAD | editor's right-click menu | |
| Compare with Index | editor's right-click menu | |
| Compare With… | editor's right-click menu | |
| Accept Current / Incoming / Both Changes | editor's right-click menu (in a block) | |
| Resolve in Merge Editor | Edit (resolving conflicts) | |
| Next / Previous Conflict | Navigate | ⌥F8 / ⌥⇧F8 |
| The Git page | View > Sidebar Pages | ⌘2 |
| Git Output | View > Panel Pages | |

## Settings

**Settings > Plugins > Git** (the chevron on Git's row):

![The plugin's settings](images/settings.png)

| Setting | Default |
|---|---|
| Who changed the caret's line, after it | on |
| Its text: `${author}`, `${ago}`, `${date}`, `${summary}`, `${hash}` | `${author}, ${ago} • ${summary}` |
| Dates: relative (3 days ago) or absolute (2026-12-03) | relative |
| Blame ignores whitespace changes | on |
| Changed lines in the gutter | on |
| Files' status in the tree | on |
| Ignored files dimmed in the tree | on |
| Fetch every N minutes (0: never) | 0 |
| Confirm before discarding changes | on |
| Pull: fast-forward only, or rebase | fast-forward only |
| A worktree's Update from Base: merge or rebase | merge |
| New worktrees' folder (empty: beside the repository) | empty |
| Accept buttons above each conflict | on |
| Open conflicted files in the merge editor | off |

## Questions

**The Git page does not show.** The folder must be inside a git repository
(a `.git` in it or above it). Check that the plugin is on in Settings >
Plugins.

**Commit fails with "Please tell me who you are".** Git has no identity on
this machine (or host). Set one in a terminal:
`git config --global user.name "Your Name"` and
`git config --global user.email you@example.com`. Your message is kept.

**I changed something in a terminal.** Kode reads it again when you come
back to the window; the Git page also watches the repository.

**What exactly did it run?** Look in Git Output.

**Something is wrong.** Open an issue at
<https://github.com/rask-project/kode-git/issues> with what you did and
what Git Output shows.
