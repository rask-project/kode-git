# Kode Git

Git in [Kode](https://rask-project.github.io/kode/), by running the user's
`git` (here, or on a host for an ssh:// folder): who changed each line, as
GitLens, and the window's branch in the status bar; the changes, commits,
worktrees and history to come. Kode's `docs/GIT.md` is the plan, its
stages marked as done.

- **Line blame**: after the caret's line, who changed it, when and why
  ("You, 3 days ago • Fix the parser"); "Uncommitted changes" for lines
  edited since. View > Toggle Line Blame; on by default.
- **File blame**: View > Toggle File Blame (⌃⌥⌘B), a column beside the line
  numbers with each line's date and author, a bar colored by age.
- **The commit**: over a label, its author, date, whole message, hash (a
  click copies it) and its page on GitHub, GitLab or Bitbucket.
- **The branch** in the status bar: its name (the commit when detached), a
  dot while the work tree has changes, ↑ ahead and ↓ behind its upstream.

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
  `qml/BranchItem.qml`.
- `qml/Service.qml`: the `Blamer`, its tip (`qml/BlameTip.qml`), the
  commands and the settings.
- `src/Git`: `git` run through the SDK's `Process` (`core.quotepath=off`,
  no prompts), its output and exit code to a callback.
- `src/Blamer`: blames the active document (again when saved, when Kode
  comes back to the front, when a setting changes) and gives Kode its
  labels (`DocumentRef.setLabels()`); a commit's details for the tip.
- `src/BranchStatus`: a folder's branch (`git status --porcelain=v2
  --branch`).
- `src/Blame`, `src/Status`: the parsers and the labels' text, colors and
  links, pure functions the tests reach (`git_core`).
- `tests/tst_git.cpp`: their tests.
- `tools/fetch-sdk.sh`: Kode's SDK from its releases.
- `.github/workflows/`: `ci.yml` (build, tests, qmllint, the zip as an
  artifact) and `release.yml` (a `v*` tag: the zip on a GitHub Release).
