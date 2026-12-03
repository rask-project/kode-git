#pragma once

#include "Git.h"

#include <Kode/Sdk/FileWatch.h>

#include <QHash>
#include <QObject>
#include <QTimer>
#include <QUrl>

#include <optional>

namespace kode::plugins::git
{

// What changed in a repository, by the plugin (a change staged, a commit)
// or outside Kode (the terminal: a repository being shown is watched, its git
// folder and logs/HEAD), for what shows its state (the page, the branch, the
// tree, the gutter, blame) to read it again.
class Events : public QObject
{
    Q_OBJECT
public:
    explicit Events(QObject *parent = nullptr);

    [[nodiscard]] static Events &shared();

    // The repository at `root` watched until as many unwatch().
    void watch(const QUrl &root);
    void unwatch(const QUrl &root);

    // Line History: `file`'s lines first…last (1-based), kept until the History section takes them.
    struct Lines {
        QUrl file;
        qint32 first{0};
        qint32 last{0};
    };
    void askLines(const QUrl &file, qint32 first, qint32 last);
    [[nodiscard]] std::optional<Lines> takeLines();

signals:
    void indexChanged();
    // A commit: the index changed too.
    void headChanged();
    void linesAsked();

private:
    struct Watched {
        // Its git folder (a worktree's own), and HEAD's commit as last read.
        QUrl gitFolder;
        QString head;
        qint64 count{0};
    };

    void readGitFolder(const QUrl &root);
    void updateUrls();
    // After a change settles: the index read again, HEAD's commit compared.
    void settle();

    Git m_git;
    sdk::FileWatch m_watch;
    QTimer m_settle;
    QHash<QUrl, Watched> m_watched;
    std::optional<Lines> m_lines;
};

} // namespace kode::plugins::git
