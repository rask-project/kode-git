#pragma once

#include "Git.h"
#include "Groups.h"

#include <QAbstractListModel>
#include <QTimer>
#include <QUrl>
#include <QtQmlIntegration/qqmlintegration.h>

namespace kode::plugins::git
{

// A folder's repository as the Git page shows it (docs/GIT.md, "The Git
// page"): its changed files by group (`git status --porcelain=v2 -z`, read
// again when the folder changes, a document is saved, Kode comes back to the
// front and after the plugin's own changes), and what the page does with
// them: stage, unstage, discard, commit. Paths are from the repository's
// root, many at a time through stdin (`--pathspec-from-file`).
class Repository : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QUrl folder READ folder WRITE setFolder NOTIFY folderChanged)
    // The repository's root, once known.
    Q_PROPERTY(QUrl root READ root NOTIFY changed)
    // In a repository (false until known, and outside one).
    Q_PROPERTY(bool known READ known NOTIFY changed)
    // Files with any change, and those staged.
    Q_PROPERTY(qint64 changeCount READ changeCount NOTIFY changed)
    Q_PROPERTY(qint64 stagedCount READ stagedCount NOTIFY changed)
    // Files with conflicts left (a merge, rebase… stopped on them).
    Q_PROPERTY(qint64 conflictCount READ conflictCount NOTIFY changed)
    Q_PROPERTY(QString branch READ branch NOTIFY changed)
    // Against its upstream (none: Push publishes the branch).
    Q_PROPERTY(bool hasUpstream READ hasUpstream NOTIFY changed)
    Q_PROPERTY(qint64 ahead READ ahead NOTIFY changed)
    Q_PROPERTY(qint64 behind READ behind NOTIFY changed)
    // What a fetch, pull or push under way does ("Pushing…"); empty: none.
    Q_PROPERTY(QString activity READ activity NOTIFY busyChanged)
    // A commit or another change under way.
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
public:
    enum Role : quint16 {
        PathRole = Qt::UserRole + 1,
        NameRole,
        FolderRole,
        LetterRole,
        ColorRole,
        CountRole,
        GroupRole,
        IsGroupRole,
        CollapsedRole,
        DeletionRole,
    };
    // commit()'s options.
    static constexpr quint32 Amend{1U};
    static constexpr quint32 SignOff{2U};
    // The tracked files' changes staged first (-a).
    static constexpr quint32 All{4U};

    explicit Repository(QObject *parent = nullptr);

    [[nodiscard]] QUrl folder() const { return m_folder; }
    void setFolder(const QUrl &folder);
    [[nodiscard]] bool known() const noexcept { return !m_root.isEmpty(); }
    [[nodiscard]] QUrl root() const { return m_root; }
    [[nodiscard]] qint64 changeCount() const noexcept { return m_changeCount; }
    [[nodiscard]] qint64 stagedCount() const noexcept { return m_stagedCount; }
    [[nodiscard]] qint64 conflictCount() const noexcept { return m_conflictCount; }
    [[nodiscard]] QString branch() const { return m_branch.name; }
    [[nodiscard]] bool hasUpstream() const noexcept { return m_branch.hasUpstream(); }
    [[nodiscard]] qint64 ahead() const noexcept { return m_branch.ahead; }
    [[nodiscard]] qint64 behind() const noexcept { return m_branch.behind; }
    [[nodiscard]] QString activity() const;
    [[nodiscard]] bool busy() const noexcept { return m_busy > 0; }

    [[nodiscard]] qint32 rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, qint32 role) const override;
    [[nodiscard]] QHash<qint32, QByteArray> roleNames() const override;

    Q_INVOKABLE void refresh();
    // A group's files shown or hidden.
    Q_INVOKABLE void toggle(qint32 group);
    // The files of a group (Group's order).
    Q_INVOKABLE [[nodiscard]] QStringList pathsIn(qint32 group) const;
    Q_INVOKABLE void open(const QString &path) const;
    // A file of the repository by its path in it.
    Q_INVOKABLE [[nodiscard]] QUrl urlOf(const QString &path) const;
    // A file's change in Kode's DiffView: a staged one HEAD against the index,
    // another the index against the work tree; untracked or conflicted, the file.
    Q_INVOKABLE void compare(const QString &path, qint32 group);
    Q_INVOKABLE void stage(const QStringList &paths);
    Q_INVOKABLE void unstage(const QStringList &paths);
    // Conflicted files staged as resolved, unless conflict markers are left
    // in some: markersLeft(those, paths) instead (stage() then stages anyway).
    Q_INVOKABLE void markResolved(const QStringList &paths);
    // Deleted and staged so: a conflict where one side deleted them, resolved by deleting.
    Q_INVOKABLE void remove(const QStringList &paths);
    // The work tree's changes lost (from the index); untracked files to the Trash.
    Q_INVOKABLE void discard(const QStringList &paths);
    Q_INVOKABLE void commit(const QString &message, quint32 options);
    // The last commit's message, for Amend: lastMessageRead().
    Q_INVOKABLE void readLastMessage();
    // With the branch's upstream (the prompts a remote asks: Kode's sheets).
    Q_INVOKABLE void fetch();
    // Fast-forward only.
    Q_INVOKABLE void pull();
    // Without an upstream, published to the first remote (-u).
    Q_INVOKABLE void push();
    // Pull, then push.
    Q_INVOKABLE void sync();

signals:
    void folderChanged();
    void changed();
    void busyChanged();
    void committed();
    void lastMessageRead(const QString &message);
    void markersLeft(const QStringList &files, const QStringList &paths);
    void failed(const QString &message);

private:
    void read();
    void readStatus();
    void rebuild();
    // `arguments` with `paths` on stdin (NUL-separated), from the root; then read again.
    void runOnPaths(QStringList arguments, const QStringList &paths);
    void run(const QStringList &arguments, const QByteArray &input, std::function<void(const Git::Result &)> done);
    void finish(const Git::Result &result);

    Git m_git;
    QTimer m_refresh;
    QUrl m_folder;
    QUrl m_root;
    Branch m_branch;
    QList<FileState> m_files;
    QList<Row> m_rows;
    qint64 m_changeCount{0};
    qint64 m_stagedCount{0};
    qint64 m_conflictCount{0};
    qint64 m_busy{0};
    // A bit per collapsed group.
    quint32 m_collapsed{0U};
    // A status read under way, and another asked meanwhile.
    quint32 m_reading{0U};
};

} // namespace kode::plugins::git
