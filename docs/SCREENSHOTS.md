# The guide's images

`docs/images/` holds the README's and the guide's images. They are taken
with Kode's screenshot tooling (`tools/screenshots/docshot.sh` in Kode's
repository, `docs/SCREENSHOTS.md` there): an isolated copy of Kode, its own
settings and home folder, on the demo project `aurora`, in front of a plain
backdrop. Retake them when the UI they show changes.

## Setting up

From Kode's repository, with this one beside it:

```sh
export KODE_DOCS_DIR=/tmp/kode-docs
export KODE_PLUGIN_PATH=$PWD/../kode-git/build/plugin   # this plugin, built
D=tools/screenshots/docshot.sh
$D setup
python3 ../kode-git/tools/screenshots/demo_repo.py tools/screenshots/demo/aurora $KODE_DOCS_DIR/home/aurora
$D demo-build
$D launch && $D backdrop on
```

`demo_repo.py` gives `aurora` a history: Ingrid Berg, Tomás Rivera and Mei
Tanaka over five months (the user is Ana Lima, so no line says "You"), a
remote one commit behind, `feature/wind-gusts` conflicting with `main`, a
worktree on `feature/hourly-chart` based on `main`, a stash, and a staged,
a changed and a new file. Run it again to start over.

Shots are 1560×880 windows plus a 28 pt margin; the PNGs are reduced to
256 colors (`docshot.sh png`), the GIFs recorded with `record` and made at
12 fps (`gif`, or ffmpeg with a crop).

## Shot list

| File | What it shows | How |
|---|---|---|
| `overview.png` | The Git page; `Forecast.cpp` alone, File Blame on, the caret on line 86 (its line blame), the gutter's marks | Git page, close the right split, ⌃⌥⌘B, scroll to line 50 |
| `blame.png` | File blame, line blame on line 18, a commit's tip | The pointer over a label of line 1; cropped to the editor's top left |
| `changed-lines.png` | Line 84's mark clicked: the old line, Revert, Stage | Click the mark, the pointer into the tip; cropped |
| `compare.png` | `ForecastView.qml`'s row clicked under Changes: index against work tree | Scrolled to line 5 |
| `history.png` | History opened, "a shorter trend window" opened, its `Forecast.cpp` clicked | Other sections folded |
| `branches.png` | `feature/wind-gusts`' right-click menu | Cropped to the left 640 pt |
| `stage-and-commit.gif` | + on Changes, Commit…, a message, ⌘↩ | `record commit 15`, cropped to the left 1120 pt, 900 px wide |
| `conflicts.png` | Merge `feature/wind-gusts` into Current: the conflict in the editor | Branch menu > Merge; scrolled; cropped |
| `merge-editor.png` | The block's Merge Editor | Sides and result scrolled to the conflict |
| `merge-editor.gif` | Accept Incoming, Accept Current, Complete Merge, Continue | `record merge 17`, 1100 px wide |
| `worktrees.png` | `hourly-chart`'s right-click menu | Cropped to the left 640 pt |
| `settings.png` | Settings > Plugins > Git | ⌘,, Plugins, Git's chevron; `shot NAME 40` |

Before committing, check each image for anything personal: paths under
your home folder, host names, other apps.
