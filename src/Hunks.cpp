#include "Hunks.h"

#include <algorithm>
#include <ranges>

namespace kode::plugins::git
{

namespace
{

// `lines`' first..first + count - 1, each after `sign`; a last line without
// its '\n' told as diff tells it.
void appendLines(QByteArray &patch, char sign, const QStringList &lines, qint64 first, qint64 count)
{
    for (const QString &line : lines.sliced(first, count)) {
        patch.append(sign);
        patch.append(line.toUtf8());
        if (!line.endsWith(u'\n')) {
            patch.append("\n\\ No newline at end of file\n");
        }
    }
}

} // namespace

QStringList linesOf(const QString &text)
{
    QStringList lines;
    qsizetype start{0};
    while (start < text.size()) {
        const qsizetype newline{text.indexOf(u'\n', start)};
        const qsizetype end{newline < 0 ? text.size() : newline + 1};
        lines.append(text.sliced(start, end - start));
        start = end;
    }
    return lines;
}

qint64 markedLine(const Hunk &hunk, qint64 lineCount)
{
    return hunk.afterCount > 0 ? hunk.after : std::min(hunk.after, std::max<qint64>(0, lineCount - 1));
}

QList<Mark> marksOf(const QList<Hunk> &hunks, qint64 lineCount)
{
    QList<Mark> marks;
    marks.reserve(hunks.size());
    std::ranges::transform(hunks, std::back_inserter(marks), [lineCount](const Hunk &hunk) {
        if (hunk.afterCount > 0) {
            return Mark{
                .line = hunk.after,
                .count = hunk.afterCount,
                .kind = hunk.beforeCount > 0 ? Mark::Changed : Mark::Added,
            };
        }
        // Removed: on the line after, or past the last one.
        return Mark{
            .line = markedLine(hunk, lineCount),
            .count = 1,
            .kind = hunk.after < lineCount ? Mark::RemovedAbove : Mark::RemovedBelow,
        };
    });
    return marks;
}

qsizetype hunkAt(const QList<Hunk> &hunks, qint64 line, qint64 lineCount)
{
    const auto found{std::ranges::find_if(hunks, [line, lineCount](const Hunk &hunk) {
        const qint64 first{markedLine(hunk, lineCount)};
        return line >= first && line < first + std::max<qint64>(1, hunk.afterCount);
    })};
    return found == hunks.end() ? -1 : std::ranges::distance(hunks.begin(), found);
}

QByteArray patchOf(const QString &path, const Hunk &hunk, const QStringList &base, const QStringList &lines)
{
    constexpr qint64 context{3};
    const QByteArray name{path.toUtf8()};
    const qint64 above{std::min(context, hunk.before)};
    const qint64 end{hunk.before + hunk.beforeCount};
    const qint64 below{std::min(context, base.size() - end)};
    const qint64 oldCount{above + hunk.beforeCount + below};
    const qint64 newCount{above + hunk.afterCount + below};
    // A count of 0 names the line before.
    const qint64 start{oldCount > 0 ? hunk.before - above + 1 : hunk.before};
    QByteArray patch{"diff --git a/" + name + " b/" + name + "\n--- a/" + name + "\n+++ b/" + name + "\n"};
    patch.append(QStringLiteral("@@ -%1,%2 +%3,%4 @@\n")
                     .arg(start)
                     .arg(oldCount)
                     .arg(newCount > 0 ? hunk.before - above + 1 : hunk.before)
                     .arg(newCount)
                     .toUtf8());
    appendLines(patch, ' ', base, hunk.before - above, above);
    appendLines(patch, '-', base, hunk.before, hunk.beforeCount);
    appendLines(patch, '+', lines, hunk.after, hunk.afterCount);
    appendLines(patch, ' ', base, end, below);
    return patch;
}

} // namespace kode::plugins::git
