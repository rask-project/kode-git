#include "ConflictText.h"

#include <algorithm>

namespace kode::plugins::git
{

namespace
{

constexpr qsizetype markerLength{7};

enum class Marker : quint8 {
    None,
    Start,
    Base,
    Separator,
    End,
};

// "<<<<<<< HEAD", "=======" alone.
[[nodiscard]] Marker markerOf(QStringView line)
{
    if (line.size() < markerLength) {
        return Marker::None;
    }
    const QChar first{line.front()};
    const bool repeated{std::ranges::all_of(line.first(markerLength), [first](QChar c) { return c == first; })};
    const bool ends{line.size() == markerLength || line.at(markerLength) == u' '};
    if (!repeated || !ends) {
        return Marker::None;
    }
    switch (first.unicode()) {
    case u'<':
        return Marker::Start;
    case u'|':
        return Marker::Base;
    case u'=':
        return line.size() == markerLength ? Marker::Separator : Marker::None;
    case u'>':
        return Marker::End;
    default:
        return Marker::None;
    }
}

// Past the line starting at `at`, its newline included.
[[nodiscard]] qint64 lineAfter(QStringView text, qint64 at)
{
    const qsizetype newline{text.indexOf(u'\n', at)};
    return newline < 0 ? text.size() : newline + 1;
}

} // namespace

QList<Conflict> conflictsIn(QStringView text)
{
    QList<Conflict> conflicts;
    Conflict open;
    Marker last{Marker::None};
    qint64 line{0};
    for (qint64 at{0}; at < text.size(); ++line) {
        const qint64 next{lineAfter(text, at)};
        const qint64 length{next - at - (next > at && text.at(next - 1) == u'\n' ? 1 : 0)};
        const Marker marker{markerOf(text.sliced(at, length))};
        if (marker == Marker::Start) {
            open = {.startAt = at, .start = line};
            last = Marker::Start;
        } else if (marker == Marker::Base && last == Marker::Start) {
            open.baseAt = at;
            open.base = line;
            last = Marker::Base;
        } else if (marker == Marker::Separator && (last == Marker::Start || last == Marker::Base)) {
            open.separatorAt = at;
            open.separator = line;
            last = Marker::Separator;
        } else if (marker == Marker::End && last == Marker::Separator) {
            open.endAt = at;
            open.end = line;
            open.after = next;
            conflicts.append(open);
            last = Marker::None;
        }
        at = next;
    }
    return conflicts;
}

ConflictSides sidesOf(QStringView text, const Conflict &conflict)
{
    const qint64 currentFrom{lineAfter(text, conflict.startAt)};
    const qint64 currentTo{conflict.baseAt >= 0 ? conflict.baseAt : conflict.separatorAt};
    const qint64 incomingFrom{lineAfter(text, conflict.separatorAt)};
    return {
        .current = text.sliced(currentFrom, currentTo - currentFrom).toString(),
        .incoming = text.sliced(incomingFrom, conflict.endAt - incomingFrom).toString(),
    };
}

Resolution resolve(QStringView text, const Conflict &conflict, ConflictSide side)
{
    const ConflictSides sides{sidesOf(text, conflict)};
    QString kept;
    if (side != ConflictSide::Incoming) {
        kept += sides.current;
    }
    if (side != ConflictSide::Current) {
        kept += sides.incoming;
    }
    return {.position = conflict.startAt, .count = conflict.after - conflict.startAt, .text = kept};
}

} // namespace kode::plugins::git
