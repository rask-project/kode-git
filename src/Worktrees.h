#pragma once

#include "Git.h"
#include "Refs.h"
#include "Remotes.h"
#include "Status.h"

#include <QAbstractListModel>
#include <QTimer>
#include <QUrl>
#include <QtQmlIntegration/qqmlintegration.h>

namespace kode::plugins::git
{

// The Git page's Worktrees section (docs/GIT.md, "Worktrees"): the
// repository's worktrees (`git worktree list --porcelain -z`), the main one
// first, each with its branch, changes and ahead/behind its upstream (its
// own `git status`), read again after the repository changes; and what is
// done with them: open, add, remove, lock, prune, repair.
class Worktrees : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    // The window's worktree's root (Repository's): its row is `current`.
    Q_PROPERTY(QUrl root READ root WRITE setRoot NOTIFY rootChanged)
    Q_PROPERTY(qint64 count READ count NOTIFY changed)
    Q_PROPERTY(qint64 missingCount READ missingCount NOTIFY changed)
    // Where new worktrees go ("…/app-worktrees/"), beside the main one.
    Q_PROPERTY(QString newFolders READ newFolders NOTIFY changed)
    // On this Mac (Reveal in Finder).
    Q_PROPERTY(bool local READ local NOTIFY rootChanged)
public:
    enum Role : quint16 {
        PathRole = Qt::UserRole + 1,
        NameRole,
        BranchRole,
        AheadRole,
        BehindRole,
        ChangedRole,
        CurrentRole,
        MainRole,
        LockedRole,
        LockReasonRole,
        MissingRole,
        HasUpstreamRole,
        // Fetching, pulling or pushing (Remotes).
        BusyRole,
    };

    explicit Worktrees(QObject *parent = nullptr);

    [[nodiscard]] QUrl root() const { return m_root; }
    void setRoot(const QUrl &root);
    [[nodiscard]] qint64 count() const noexcept { return m_rows.size(); }
    [[nodiscard]] qint64 missingCount() const noexcept;
    [[nodiscard]] bool local() const { return m_root.isLocalFile(); }
    [[nodiscard]] QString newFolders() const { return folderFor({}); }

    [[nodiscard]] qint32 rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, qint32 role) const override;
    [[nodiscard]] QHash<qint32, QByteArray> roleNames() const override;

    // In its window, or a new one; `here`: this window.
    Q_INVOKABLE void open(const QString &path, bool here) const;
    // Where a worktree for `branch` goes by default.
    Q_INVOKABLE [[nodiscard]] QString folderFor(const QString &branch) const;
    // A worktree at `folder` on `branch`: an existing local branch, else a
    // new one from HEAD; opened in a new window once made.
    Q_INVOKABLE void add(const QString &branch, const QString &folder);
    // Its windows and documents closed first (Workspace.closeFolder(): a
    // document kept stops it); with changes and not `force`d: dirty(path).
    Q_INVOKABLE void remove(const QString &path, bool force);
    // Its branch with its upstream, as Remotes does for the window's
    // repository: pull then push; each alone; without an upstream, Push
    // publishes it.
    Q_INVOKABLE void sync(const QString &path);
    Q_INVOKABLE void pull(const QString &path);
    Q_INVOKABLE void push(const QString &path);
    Q_INVOKABLE void lock(const QString &path, const QString &reason);
    Q_INVOKABLE void unlock(const QString &path);
    Q_INVOKABLE void prune();
    Q_INVOKABLE void repair();
    Q_INVOKABLE void reveal(const QString &path) const;
    Q_INVOKABLE void copyPath(const QString &path) const;

signals:
    void rootChanged();
    void changed();
    void failed(const QString &message);
    void dirty(const QString &path);

private:
    struct Row {
        WorktreeRef worktree;
        Branch status;
    };

    void read();
    void removeNow(const QString &path, bool force);
    void runRemote(const QString &path, Remotes::Action action);
    void activityChanged(const QUrl &root);
    void folderClosed(const QUrl &folder, bool closed);
    void readStatus(qint32 row);
    // Failures told; `dirtyPath`: a refused remove's (dirty()); `opened`: a folder opened once done.
    void run(const QStringList &arguments, const QString &dirtyPath = {}, const QString &opened = {});
    [[nodiscard]] QUrl urlOf(const QString &path) const;

    Git m_git;
    QTimer m_refresh;
    QUrl m_root;
    QList<Row> m_rows;
    // The worktree waiting for its windows to close.
    QString m_removing;
    quint32 m_reading{0U};
    // The rows' status reads drop for an older list.
    quint32 m_generation{0U};
    bool m_forceRemove{false};
};

} // namespace kode::plugins::git
