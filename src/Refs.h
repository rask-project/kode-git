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

// The format refsOf() reads (`git for-each-ref --format=…`): fields split by NUL.
[[nodiscard]] QString refsFormat();

// The branches of `for-each-ref refs/heads refs/remotes` in refsFormat(): the
// current one first, then the local ones, then the remotes' (their HEADs left out).
[[nodiscard]] QList<BranchRef> refsOf(QByteArrayView output);

} // namespace kode::plugins::git
