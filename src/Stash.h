#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

namespace kode::plugins::git
{

struct StashEntry {
    // "stash@{0}"
    QString ref;
    QString hash;
    // Its message ("WIP on main: a1b2c3d Fix" gives "Fix", the commit's subject).
    QString message;
    // The branch it was made on.
    QString branch;
    qint64 time{0};
};

// The arguments that list them for stashesOf().
[[nodiscard]] QList<QString> stashListArguments();
// `git stash list -z --format=%gd%x1f%H%x1f%ct%x1f%gs`.
[[nodiscard]] QList<StashEntry> stashesOf(const QByteArray &output);

} // namespace kode::plugins::git
