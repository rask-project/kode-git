#pragma once

#include <QList>
#include <QString>
#include <QStringView>

namespace kode::plugins::git
{

// A conflict git left in a file: <<<<<<< current, ||||||| base (diff3),
// ======= then incoming, >>>>>>>.
struct Conflict {
    // Where each marker's line starts (characters); baseAt -1: no base.
    qint64 startAt{0};
    qint64 baseAt{-1};
    qint64 separatorAt{0};
    qint64 endAt{0};
    // Past the >>>>>>> line, its newline included.
    qint64 after{0};
    // The markers' lines.
    qint64 start{0};
    qint64 base{-1};
    qint64 separator{0};
    qint64 end{0};
};

enum class ConflictSide : quint8 {
    Current,
    Incoming,
    Both,
};

// Characters [position, position + count) replaced by `text`.
struct Resolution {
    qint64 position{0};
    qint64 count{0};
    QString text;
};

// A block's two sides' text, without the markers.
struct ConflictSides {
    QString current;
    QString incoming;
};

// Lines end with '\n'; a block missing a marker is not one.
[[nodiscard]] QList<Conflict> conflictsIn(QStringView text);
// The block replaced by one side (both: current then incoming).
[[nodiscard]] Resolution resolve(QStringView text, const Conflict &conflict, ConflictSide side);

[[nodiscard]] ConflictSides sidesOf(QStringView text, const Conflict &conflict);

} // namespace kode::plugins::git
