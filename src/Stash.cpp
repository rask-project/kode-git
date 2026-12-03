#include "Stash.h"

#include <QRegularExpression>

namespace kode::plugins::git
{

QList<QString> stashListArguments()
{
    return {
        QStringLiteral("stash"),
        QStringLiteral("list"),
        QStringLiteral("-z"),
        QStringLiteral("--format=%gd%x1f%H%x1f%ct%x1f%gs")
    };
}

QList<StashEntry> stashesOf(const QByteArray &output)
{
    // "On main: message", "WIP on main: a1b2c3d subject".
    static const QRegularExpression wip{QStringLiteral(R"(^WIP on ([^:]+): [0-9a-f]+ (.*)$)")};
    static const QRegularExpression on{QStringLiteral(R"(^On ([^:]+): (.*)$)")};
    QList<StashEntry> entries;
    for (const QByteArray &record : output.split('\0')) {
        const QList<QByteArray> fields{record.split('\x1f')};
        if (fields.size() < 4) {
            continue;
        }
        StashEntry entry{
            .ref = QString::fromUtf8(fields.at(0)),
            .hash = QString::fromUtf8(fields.at(1)),
            .message = {},
            .branch = {},
            .time = fields.at(2).toLongLong(),
        };
        const QString text{QString::fromUtf8(fields.at(3))};
        QRegularExpressionMatch match{wip.match(text)};
        if (!match.hasMatch()) {
            match = on.match(text);
        }
        entry.branch = match.hasMatch() ? match.captured(1) : QString{};
        entry.message = match.hasMatch() ? match.captured(2) : text;
        entries.append(std::move(entry));
    }
    return entries;
}

} // namespace kode::plugins::git
