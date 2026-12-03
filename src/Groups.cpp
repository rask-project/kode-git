#include "Groups.h"

#include <algorithm>
#include <array>

namespace kode::plugins::git
{

namespace
{

[[nodiscard]] bool isIn(const FileState &file, Group group)
{
    switch (group) {
    case Group::Conflicts:
        return file.kind == FileState::Kind::Conflicted;
    case Group::Staged:
        return file.isStaged();
    case Group::Changes:
        return file.isUnstaged();
    case Group::Untracked:
        return file.kind == FileState::Kind::Untracked;
    }
    return false;
}

// A change's letter: 'M', 'A', 'D', 'R'… as the tree's.
[[nodiscard]] FileState::Kind kindOf(char change)
{
    switch (change) {
    case 'A':
        return FileState::Kind::Added;
    case 'D':
        return FileState::Kind::Deleted;
    case 'R':
    case 'C':
        return FileState::Kind::Renamed;
    default:
        return FileState::Kind::Modified;
    }
}

[[nodiscard]] Look lookIn(const FileState &file, Group group)
{
    switch (group) {
    case Group::Staged:
        return lookOf(kindOf(file.staged));
    case Group::Changes:
        return lookOf(kindOf(file.unstaged));
    case Group::Conflicts:
    case Group::Untracked:
        return lookOf(file.kind);
    }
    return {};
}

[[nodiscard]] Row fileRow(const FileState &file, Group group)
{
    const qsizetype slash{file.path.lastIndexOf(u'/')};
    const Look look{lookIn(file, group)};
    return {
        .path = file.path,
        .name = slash < 0 ? file.path : file.path.sliced(slash + 1),
        .folder = slash < 0 ? QString{} : file.path.first(slash),
        .letter = look.letter,
        .color = look.color,
        .count = 0,
        .group = group,
        .isGroup = false,
        .collapsed = false,
        .deletion = group == Group::Conflicts && (file.staged == 'D' || file.unstaged == 'D'),
    };
}

} // namespace

QList<Row> rowsOf(const QList<FileState> &files, quint32 collapsed)
{
    constexpr std::array groups{Group::Conflicts, Group::Staged, Group::Changes, Group::Untracked};
    QList<Row> rows;
    for (const Group group : groups) {
        QList<FileState> in;
        std::ranges::copy_if(files, std::back_inserter(in), [group](const FileState &file) {
            return isIn(file, group);
        });
        if (in.isEmpty()) {
            continue;
        }
        const bool folded{(collapsed & (1U << static_cast<quint32>(group))) != 0U};
        rows.append({
            .path = {},
            .name = {},
            .folder = {},
            .letter = {},
            .color = {},
            .count = in.size(),
            .group = group,
            .isGroup = true,
            .collapsed = folded,
            .deletion = false,
        });
        if (folded) {
            continue;
        }
        std::ranges::sort(in, {}, &FileState::path);
        std::ranges::transform(in, std::back_inserter(rows), [group](const FileState &file) {
            return fileRow(file, group);
        });
    }
    return rows;
}

QStringList pathsIn(const QList<FileState> &files, Group group)
{
    QStringList paths;
    for (const FileState &file : files) {
        if (isIn(file, group)) {
            paths.append(file.path);
        }
    }
    return paths;
}

} // namespace kode::plugins::git
