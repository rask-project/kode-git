# Kode plugin template

The start of every [Kode](https://rask-project.github.io/kode/) plugin: a
command (Edit > Sort Lines) handled by a QML service and C++, its tests,
and the workflows that build, test and publish its zip. Kode's
`docs/PLUGINS.md` has what a plugin can do and the manifest's keys.

## Starting a plugin

1. Use this template on GitHub (or copy it), as `kode-<name>`.
2. In `kode-plugin.json`: `id`, `name`, `description`, `module`
   (`KodePlugins.<Name>`), `icon` (an SF Symbol's name) and what it
   contributes.
3. In `CMakeLists.txt`: the project's name, the target
   (`kodeplugin_<name>`) and its files. In `qml/` and `src/`: the
   module's name in the imports and `namespace kode::plugins::<name>`.
4. Replace this README.

## Building

Against Kode's plugin SDK: the `KodeSdk-<version>-macos-arm64.tar.xz` of a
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

- `kode-plugin.json`: the manifest. It activates on its command, with a
  service (`qml/Service.qml`).
- `qml/Service.qml`: the service; its `Command` runs `Lines.sort()`.
- `src/Lines`: the command's work (QML singleton) on the active document,
  one undo step. `src/Sorting`: what it does, as a pure function the tests
  reach.
- `tests/tst_sorting.cpp`: `Sorting`'s tests.
- `tools/fetch-sdk.sh`: Kode's SDK from its releases.
- `.github/workflows/`: `ci.yml` (build, tests, qmllint, the zip as an
  artifact) and `release.yml` (a `v*` tag: the zip on a GitHub Release).
