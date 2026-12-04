#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

namespace kode::plugins::git
{

// Lines before..before + beforeCount - 1 of the index's text became
// after..after + afterCount - 1 of the document's (0-based; a count of 0:
// lines inserted or removed there).
struct Hunk {
    qint64 before{0};
    qint64 beforeCount{0};
    qint64 after{0};
    qint64 afterCount{0};
};

// A gutter mark, as Kode's LineMark (the same kinds).
struct Mark {
    static constexpr quint64 Added{1U};
    static constexpr quint64 Changed{2U};
    static constexpr quint64 RemovedAbove{4U};
    static constexpr quint64 RemovedBelow{8U};

    qint64 line{0};
    qint64 count{1};
    quint64 kind{Changed};
};

// A text's lines, each with its '\n' (the last may have none).
[[nodiscard]] QStringList linesOf(const QString &text);

// The marks of `hunks` in a document of `lineCount` lines: lines added,
// changed, or removed (marked on the line after them, or the last one's end).
[[nodiscard]] QList<Mark> marksOf(const QList<Hunk> &hunks, qint64 lineCount);

// The hunk whose mark is on `line`; -1: none.
[[nodiscard]] qsizetype hunkAt(const QList<Hunk> &hunks, qint64 line, qint64 lineCount);

// The document's line where `hunk`'s mark is.
[[nodiscard]] qint64 markedLine(const Hunk &hunk, qint64 lineCount);

// A patch of `hunk` alone for `git apply --cached`: the index's lines
// (`base`) replaced by the document's (`lines`), `path` from the root; with
// up to 3 lines of the index around it, which git checks: a stale `base`
// is refused, not applied elsewhere.
[[nodiscard]] QByteArray
patchOf(const QString &path, const Hunk &hunk, const QStringList &base, const QStringList &lines);

// The index's text (`base`) with the document's lines first..last (0-based)
// of each change staged and the rest left as they are: a changed line pairs
// with the index's line it replaced; lines only removed go when their mark's
// line is selected, the extra removed lines of a change when all of it is.
[[nodiscard]] QString
stagedText(const QStringList &base, const QStringList &lines, const QList<Hunk> &hunks, qint64 first, qint64 last);

} // namespace kode::plugins::git
