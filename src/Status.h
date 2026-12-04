#pragma once

#include <QByteArrayView>
#include <QList>
#include <QString>
#include <QVersionNumber>

namespace kode::plugins::git
{

// Where a work tree is: its branch.
struct Branch {
    static constexpr quint64 Detached{1U};
    static constexpr quint64 HasUpstream{2U};
    static constexpr quint64 HasChanges{4U};
    // A repository without commits yet ("(initial)").
    static constexpr quint64 NoCommits{8U};

    // The branch, or the short commit when detached.
    QString name;
    qint64 ahead{0};
    qint64 behind{0};
    quint64 flags{0};

    [[nodiscard]] bool detached() const noexcept { return (flags & Detached) != 0U; }
    [[nodiscard]] bool hasUpstream() const noexcept { return (flags & HasUpstream) != 0U; }
    [[nodiscard]] bool hasChanges() const noexcept { return (flags & HasChanges) != 0U; }
    [[nodiscard]] bool noCommits() const noexcept { return (flags & NoCommits) != 0U; }
};

// A file's state against HEAD and the index, as the tree shows it.
struct FileState {
    enum class Kind : quint8 {
        Modified,
        Added,
        Deleted,
        Renamed,
        Untracked,
        Ignored,
        Conflicted
    };

    // From the repository's root, '/' between its parts; a folder's ends in '/'.
    QString path;
    Kind kind{Kind::Modified};
    // git's XY: the index's change and the work tree's ('.': none; '?' both
    // for an untracked file, '!' for an ignored one).
    char staged{'.'};
    char unstaged{'.'};

    [[nodiscard]] bool isStaged() const noexcept
    {
        return kind != Kind::Conflicted && staged != '.' && staged != '?' && staged != '!';
    }
    [[nodiscard]] bool isUnstaged() const noexcept
    {
        return kind != Kind::Conflicted && unstaged != '.' && unstaged != '?' && unstaged != '!';
    }
};

struct Status {
    Branch branch;
    QList<FileState> files;
};

// `git status --porcelain=v2 --branch -z` (with untracked and ignored files or not).
[[nodiscard]] Status parseStatus(QByteArrayView porcelain);

// The tree's letter and color ("#rrggbb") for a state; ignored files have none (dimmed).
struct Look {
    QString letter;
    QString color;
};
[[nodiscard]] Look lookOf(FileState::Kind kind);

// `git version`'s ("git version 2.39.3 (Apple Git-146)"); null when it is not that.
[[nodiscard]] QVersionNumber gitVersionOf(QByteArrayView output);
// What the plugin needs (switch, restore, status --porcelain=v2, blame --contents).
inline const QVersionNumber leastGit{2, 25};

} // namespace kode::plugins::git
