#pragma once

#include <QByteArrayView>
#include <QList>
#include <QString>

namespace kode::plugins::git
{

// A branch as the Git page's Branches section shows it.
struct BranchRef {
    // Checked out in this worktree.
    static constexpr quint32 Current{1U};
    // A remote's ("origin/main").
    static constexpr quint32 Remote{2U};
    // Its upstream is gone from the remote.
    static constexpr quint32 Gone{4U};

    // "main", or "origin/main" for a remote's.
    QString name;
    // Its upstream ("origin/main"), empty: none.
    QString upstream;
    // The worktree it is checked out in, empty: none.
    QString worktree;
    qint64 ahead{0};
    qint64 behind{0};
    quint32 flags{0U};

    [[nodiscard]] bool current() const noexcept { return (flags & Current) != 0U; }
    [[nodiscard]] bool remote() const noexcept { return (flags & Remote) != 0U; }
};

// A worktree as `git worktree list --porcelain` tells it.
struct WorktreeRef {
    // The repository's own (the first listed).
    static constexpr quint32 Main{1U};
    static constexpr quint32 Detached{2U};
    static constexpr quint32 Locked{4U};
    // Its folder is gone: `git worktree prune` removes it.
    static constexpr quint32 Missing{8U};
    static constexpr quint32 Bare{16U};

    QString path;
    // Its branch ("feature"), empty when detached.
    QString branch;
    QString head;
    QString lockReason;
    quint32 flags{0U};

    [[nodiscard]] bool main() const noexcept { return (flags & Main) != 0U; }
    [[nodiscard]] bool locked() const noexcept { return (flags & Locked) != 0U; }
    [[nodiscard]] bool missing() const noexcept { return (flags & Missing) != 0U; }
};

// `git worktree list --porcelain -z`'s worktrees, the main one first (a bare repository's left out).
[[nodiscard]] QList<WorktreeRef> worktreesOf(QByteArrayView output);

// Where a new worktree for `branch` goes: `<repository>-worktrees/<branch>`
// beside the repository at `root` ('/' in the branch as '-').
[[nodiscard]] QString worktreeFolder(const QString &root, const QString &branch);

// `git worktree add`'s arguments for a worktree at `folder`: a new branch
// `name` from `start` (empty: HEAD), an existing local branch `name`, or a
// remote's branch `name` ("origin/x") tracked by a new local one ("x").
enum class WorktreeBranch : quint8 {
    New,
    Local,
    Remote
};
[[nodiscard]] QStringList
worktreeAddArguments(WorktreeBranch kind, const QString &name, const QString &folder, const QString &start);

// The format refsOf() reads (`git for-each-ref --format=…`): fields split by NUL.
[[nodiscard]] QString refsFormat();

// The branches of `for-each-ref refs/heads refs/remotes` in refsFormat(): the
// current one first, then the local ones, then the remotes' (their HEADs left out).
[[nodiscard]] QList<BranchRef> refsOf(QByteArrayView output);

} // namespace kode::plugins::git
