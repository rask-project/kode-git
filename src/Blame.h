#pragma once

#include <QByteArrayView>
#include <QList>
#include <QString>

#include <optional>

namespace kode::plugins::git
{

// A commit as blame tells it.
struct Commit {
    QString hash;
    QString author;
    QString email;
    QString summary;
    // The file's path in that commit, from the repository's root.
    QString path;
    // Seconds since the epoch.
    qint64 time{0};

    // The lines not committed yet (git's all-zero hash).
    [[nodiscard]] bool uncommitted() const;
};

// Lines line..line + count - 1 (0-based) last changed by commits[commit],
// where they were lines origin..origin + count - 1 of its file.
struct BlameRun {
    qint64 line{0};
    qint64 count{1};
    qint64 commit{0};
    qint64 origin{0};
};

struct Blame {
    QList<Commit> commits;
    QList<BlameRun> runs;
};

// `git blame --porcelain`'s output; nothing when it is not that.
[[nodiscard]] std::optional<Blame> parseBlame(QByteArrayView porcelain);

// "just now", "5 minutes ago", "3 days ago", "2 years ago": `then` from `now`.
[[nodiscard]] QString relativeTime(qint64 then, qint64 now);

// What follows the caret's line: "Ann Smith, 3 days ago • Fix the parser";
// "You" for the user's own (by `email`), and the lines not committed yet.
// `format`'s ${author}, ${ago} (a date with `absolute`), ${date}, ${summary}, ${hash} (short).
[[nodiscard]] QString annotation(
    const Commit &commit,
    const QString &email,
    qint64 now,
    const QString &format = QStringLiteral("${author}, ${ago} • ${summary}"),
    bool absolute = false
);

// The gutter column's: "2024-01-02 Ann Smith", the name cut to `nameLength`.
[[nodiscard]] QString columnText(const Commit &commit, const QString &email, qsizetype nameLength);

// The commit's page on GitHub, GitLab or Bitbucket from the remote's URL
// (https or ssh); empty for another host.
[[nodiscard]] QString commitLink(const QString &remote, const QString &hash);

// The commit's file at `line` (0-based) on GitHub, GitLab or Bitbucket; empty for another host.
[[nodiscard]] QString lineLink(const QString &remote, const QString &hash, const QString &path, qint64 line);

// Runs of the same commit side by side joined (the gutter's blocks), whatever their origins.
[[nodiscard]] QList<BlameRun> joinedRuns(const QList<BlameRun> &runs);

// What a commit changed around its file's `line` (0-based), from `git show
// -U0`'s patch of that file: the hunk's removed and added lines ("-…",
// "+…"), at most `most`; empty when no hunk holds it.
[[nodiscard]] QString hunkAround(QByteArrayView patch, qint64 line, qsizetype most = 12);

// The age bar's color ("#rrggbb"): the newest warm, the oldest cold, as GitLens' heatmap.
[[nodiscard]] QString ageColor(qint64 time, qint64 oldest, qint64 newest);

} // namespace kode::plugins::git
