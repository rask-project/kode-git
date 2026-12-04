cmake_minimum_required(VERSION 3.21)

project(kode-git VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core Qml Quick Test)
qt_standard_project_setup(REQUIRES 6.12)

# Kode's SDK: KodeSdk_DIR its release's lib/cmake/KodeSdk (tools/fetch-sdk.sh),
# or a Kode build's sdk/.
find_package(KodeSdk 1.6 REQUIRED)

# What the tests reach without Kode.
add_library(git_core STATIC src/Blame.h src/Blame.cpp src/Groups.h src/Groups.cpp src/Hunks.h src/Hunks.cpp src/Status.h src/Status.cpp src/Refs.h src/Refs.cpp src/Log.h src/Log.cpp src/Operation.h src/Operation.cpp src/ConflictText.h src/ConflictText.cpp src/Stash.h src/Stash.cpp)
target_include_directories(git_core PUBLIC src)
target_link_libraries(git_core PUBLIC Qt6::Core)
set_target_properties(git_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Laid out in build/plugin as Kode loads it (kode --plugin-folder build/plugin);
# package-plugin makes its zip.
kode_add_plugin(kodeplugin_git
    MANIFEST kode-plugin.json
    QML_FILES qml/Service.qml qml/BlameTip.qml qml/BranchItem.qml qml/BranchList.qml qml/BranchMenu.qml qml/ChangeTip.qml qml/GitPage.qml qml/WorktreeList.qml qml/SectionTitle.qml qml/NewWorktreeSheet.qml qml/HistoryList.qml qml/OperationBar.qml qml/StashList.qml qml/OutputPage.qml qml/ChangedFileRow.qml
    SOURCES
        src/Git.h src/Git.cpp
        src/Blamer.h src/Blamer.cpp
        src/Changes.h src/Changes.cpp
        src/Events.h src/Events.cpp
        src/Repository.h src/Repository.cpp
        src/BranchStatus.h src/BranchStatus.cpp
        src/Branches.h src/Branches.cpp
        src/Remotes.h src/Remotes.cpp
        src/Worktrees.h src/Worktrees.cpp
        src/History.h src/History.cpp
        src/RepositoryState.h src/RepositoryState.cpp
        src/Conflicts.h src/Conflicts.cpp
        src/Stashes.h src/Stashes.cpp
        src/OutputLog.h src/OutputLog.cpp
        src/Options.h src/Options.cpp
        src/MergeEditor.h src/MergeEditor.cpp
        src/Decorations.h src/Decorations.cpp
)
target_link_libraries(kodeplugin_git PRIVATE git_core)

foreach(target git_core kodeplugin_git)
    target_compile_options(${target} PRIVATE -fno-exceptions -Wall -Wextra)
endforeach()

enable_testing()
add_subdirectory(tests)
