#pragma once

#include "Status.h"

#include <QList>
#include <QString>

namespace kode::plugins::git
{

// The Git page's groups, in order.
enum class Group : quint8 {
    Conflicts,
    Staged,
    Changes,
    Untracked
};
inline constexpr qint32 groupCount{4};

// One row of the page's list: a group's title (its file count) or a file
// in it (its letter and color for that group: a file staged and changed
// again is in both, M in each).
struct Row {
    // From the repository's root.
    QString path;
    QString name;
    // The file's folder from the root, empty at the root.
    QString folder;
    QString letter;
    QString color;
    qint64 count{0};
    Group group{Group::Changes};
    bool isGroup{false};
    bool collapsed{false};
    // A conflict where one side deleted the file: kept (add) or deleted (rm), no markers to resolve.
    bool deletion{false};
};

// The rows of `files`, empty groups left out, a collapsed group's files too
// (`collapsed`: a bit per group).
[[nodiscard]] QList<Row> rowsOf(const QList<FileState> &files, quint32 collapsed);

// The files of `group` in `files`.
[[nodiscard]] QStringList pathsIn(const QList<FileState> &files, Group group);

} // namespace kode::plugins::git
