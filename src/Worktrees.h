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
    // New Worktree's lists (readBranches()): local branches checked out
    // nowhere, remotes' branches without a local one, and where a new
    // branch may start (HEAD, the local and the remotes' branches).
    Q_PROPERTY(QStringList freeBranches READ freeBranches NOTIFY branchesRead)
    Q_PROPERTY(QStringList remoteBranches READ remoteBranches NOTIFY branchesRead)
    Q_PROPERTY(QStringList startPoints READ startPoints NOTIFY branchesRead)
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
        // The branch it comes from (`branch.<name>.kodeBase`, else the main worktree's); none for the main one.
        BaseRole,
    };

    explicit Worktrees(QObject *parent = nullptr);

    [[nodiscard]] QUrl root() const { return m_root; }
    void setRoot(const QUrl &root);
    [[nodiscard]] qint64 count() const noexcept { return m_rows.size(); }
    [[nodiscard]] qint64 missingCount() const noexcept;
    [[nodiscard]] bool local() const { return m_root.isLocalFile(); }
    [[nodiscard]] QString newFolders() const { return folderFor({}); }
    [[nodiscard]] QStringList freeBranches() const { return m_freeBranches; }
    [[nodiscard]] QStringList remoteBranches() const { return m_remoteBranches; }
    [[nodiscard]] QStringList startPoints() const { return m_startPoints; }

    [[nodiscard]] qint32 rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, qint32 role) const override;
    [[nodiscard]] QHash<qint32, QByteArray> roleNames() const override;

    // In its window, or a new one; `here`: this window.
    Q_INVOKABLE void open(const QString &path, bool here) const;
    // Where a worktree for `branch` goes by default.
    Q_INVOKABLE [[nodiscard]] QString folderFor(const QString &branch) const;
    Q_INVOKABLE void readBranches();
    // A worktree at `folder` (empty: folderFor()) on a new branch `name`
    // from `start` (empty: HEAD), or on an existing one (a remote's tracked
    // by a new local branch); `open`: in a new window once made.
    Q_INVOKABLE void add(bool newBranch, const QString &name, const QString &folder, const QString &start, bool open);
    // Its windows and documents closed first (Workspace.closeFolder(): a
    // document kept stops it); with changes and not `force`d: dirty(path);
    // `withBranch`: its branch deleted after it (`-d`: refused unless merged).
    Q_INVOKABLE void remove(const QString &path, bool force, bool withBranch);
    // Its branch with its upstream, as Remotes does for the window's
    // repository: pull then push; each alone; without an upstream, Push
    // publishes it.
    Q_INVOKABLE void sync(const QString &path);
    // Sync for each worktree with an upstream and no changes, one after
    // another; syncedAll() tells what was synced, skipped and failed.
    Q_INVOKABLE void syncAll();
    // The window's document against the same file in the worktree at
    // `path`, in Kode's DiffView (missing there: an empty side).
    Q_INVOKABLE void compareActive(const QString &path);
    Q_INVOKABLE void pull(const QString &path);
    Q_INVOKABLE void push(const QString &path);
    // `branch` (a local one checked out nowhere) checked out there.
    Q_INVOKABLE void switchBranch(const QString &path, const QString &branch);
    // To `folder` (`git worktree move`); Kode's documents and windows follow.
    Q_INVOKABLE void move(const QString &path, const QString &folder);
    Q_INVOKABLE void lock(const QString &path, const QString &reason);
    Q_INVOKABLE void unlock(const QString &path);
    Q_INVOKABLE void prune();
    Q_INVOKABLE void repair();
    // Its base merged (or rebased onto: Options' updateByRebase) into its branch; conflicts there: conflictsIn(path).
    Q_INVOKABLE void updateFromBase(const QString &path);
    // Its branch merged into its base, where the base is checked out;
    // `squash`: as one commit there (git's squash message).
    Q_INVOKABLE void mergeIntoBase(const QString &path, bool squash);
    // `base` kept as its branch's base (git's config: the terminal and other worktrees see it).
    Q_INVOKABLE void setBase(const QString &path, const QString &base);
    Q_INVOKABLE void reveal(const QString &path) const;
    Q_INVOKABLE void copyPath(const QString &path) const;
    // The branch checked out in the worktree at `path`; empty: none.
    Q_INVOKABLE [[nodiscard]] QString branchOf(const QString &path) const;
    // A terminal there (Konsoll, else Terminal); on this Mac only.
    Q_INVOKABLE void openTerminal(const QString &path) const;

signals:
    void rootChanged();
    void changed();
    void branchesRead();
    void failed(const QString &message);
    void dirty(const QString &path);
    // A command it ran (add, remove, lock…) ended, well or not.
    void finished();
    void syncedAll(const QString &summary);
    // A merge or rebase stopped on conflicts in the worktree at `path`: resolved there.
    void conflictsIn(const QString &path);
    // Its branch merged into its base: the worktree at `path` may go.
    void mergedIntoBase(const QString &path);

private:
    struct Row {
        WorktreeRef worktree;
        Branch status;
    };

    void read();
    void readBases();
    void removeNow(const QString &path, bool force, const QString &branch);
    void runRemote(const QString &path, Remotes::Action action);
    void activityChanged(const QUrl &root);
    void syncNext();
    void folderClosed(const QUrl &folder, bool closed);
    void readStatus(qint32 row);
    // Failures told; `dirtyPath`: a refused remove's (dirty()); `opened`: a folder opened once done.
    void run(const QStringList &arguments, const QString &dirtyPath = {}, const QString &opened = {});
    [[nodiscard]] QUrl urlOf(const QString &path) const;
    [[nodiscard]] QString baseOf(const Row &row) const;
    [[nodiscard]] const Row *rowAt(const QString &path) const;
    // `arguments` run in the worktree at `path`; conflicts: conflictsIn(path);
    // done well and `merged` given: mergedIntoBase(merged).
    void runIn(const QString &path, const QStringList &arguments, const QString &merged = {});
    // Update from Base's steps: `base` fast-forwarded to `remote`'s `ref`, then merged (or rebased onto) in `path`.
    void fastForwardBase(const QString &path, const QString &base, const QString &remote, const QString &ref);
    void mergeBase(const QString &path, const QString &base);

    Git m_git;
    QTimer m_refresh;
    QUrl m_root;
    QList<Row> m_rows;
    // Each branch's base, from git's config.
    QHash<QString, QString> m_bases;
    QStringList m_freeBranches;
    QStringList m_remoteBranches;
    QStringList m_startPoints;
    // Sync All: the worktrees left, the one syncing, and what came of each.
    QStringList m_syncQueue;
    QString m_syncing;
    QStringList m_synced;
    QStringList m_syncSkipped;
    QStringList m_syncFailed;
    // The worktree waiting for its windows to close, and its branch to delete after it.
    QString m_removing;
    QString m_removingBranch;
    quint32 m_reading{0U};
    // The rows' status reads drop for an older list.
    quint32 m_generation{0U};
    bool m_forceRemove{false};
};

} // namespace kode::plugins::git
