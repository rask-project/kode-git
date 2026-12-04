#pragma once

#include <QByteArrayView>
#include <QList>
#include <QString>
#include <QStringList>

namespace kode::plugins::git
{

// A commit as the Git page's History section shows it.
struct CommitRef {
    QString hash;
    QString shortHash;
    QStringList parents;
    QString author;
    QString email;
    // Its branches and tags, as `%D` tells them ("HEAD -> main, tag: v1").
    QString refs;
    QString summary;
    // Seconds since the epoch.
    qint64 time{0};
};

// A file a commit changed (`git diff-tree --name-status`).
struct ChangedFile {
    QString path;
    // Where it came from when renamed or copied.
    QString oldPath;
    // 'A', 'M', 'D', 'R', 'C', 'T'.
    QChar status;
};

// What the History section asks of `git log`.
struct LogQuery {
    // A file's history (followed through renames); empty: the repository's.
    QString path;
    // In the message; "@name": by author; "/path": touching a file or folder (from the root; the repository's history).
    QString filter;
    qint64 skip{0};
    // With `path`, its lines first…last (1-based, `log -L`); 0: the whole file.
    qint32 first{0};
    qint32 last{0};
    qint32 count{50};
};

[[nodiscard]] QStringList logArguments(const LogQuery &query);
// `git log` in logArguments()' format; anything after a commit's fields (a diff) ignored.
[[nodiscard]] QList<CommitRef> commitsOf(QByteArrayView output);
// `git diff-tree -r -z --name-status`'s files.
[[nodiscard]] QList<ChangedFile> changedFilesOf(QByteArrayView output);

} // namespace kode::plugins::git
