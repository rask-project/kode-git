#include "Log.h"

#include <algorithm>
#include <ranges>

namespace kode::plugins::git
{

namespace
{

constexpr char recordSeparator{'\x1e'};
constexpr char fieldSeparator{'\x1f'};
constexpr qsizetype fieldCount{8};

[[nodiscard]] QString text(QByteArrayView bytes)
{
    return QString::fromUtf8(bytes);
}

[[nodiscard]] CommitRef commitOf(QByteArrayView record)
{
    QList<QByteArrayView> fields;
    fields.reserve(fieldCount);
    for (const auto field : std::views::split(record, fieldSeparator)) {
        fields.emplace_back(field.data(), static_cast<qsizetype>(field.size()));
    }
    if (fields.size() < fieldCount) {
        return {};
    }
    // The summary ends its line; what follows is the commit's diff (`log -L`).
    QByteArrayView summary{fields.at(7)};
    if (const qsizetype end{summary.indexOf('\n')}; end >= 0) {
        summary = summary.first(end);
    }
    return {
        .hash = text(fields.at(0)),
        .shortHash = text(fields.at(1)),
        .parents = text(fields.at(2)).split(u' ', Qt::SkipEmptyParts),
        .author = text(fields.at(3)),
        .email = text(fields.at(4)),
        .refs = text(fields.at(6)),
        .summary = text(summary),
        .time = fields.at(5).toLongLong(),
    };
}

} // namespace

QStringList logArguments(const LogQuery &query)
{
    QStringList arguments{
        QStringLiteral("log"),
        QStringLiteral("--format=%x1e%H%x1f%h%x1f%P%x1f%an%x1f%ae%x1f%at%x1f%D%x1f%s"),
        QStringLiteral("-n%1").arg(query.count),
    };
    if (query.skip > 0) {
        arguments.append(QStringLiteral("--skip=%1").arg(query.skip));
    }
    const QString filter{query.filter.trimmed()};
    const bool byPath{filter.startsWith(u'/') && query.path.isEmpty()};
    if (!filter.isEmpty() && !byPath) {
        const bool author{filter.startsWith(u'@')};
        arguments.append({
            QStringLiteral("--regexp-ignore-case"),
            QStringLiteral("--fixed-strings"),
            author ? QStringLiteral("--author=") + filter.sliced(1) : QStringLiteral("--grep=") + filter,
        });
    }
    if (byPath && filter.size() > 1) {
        // From the root wherever git runs; globs as git takes them.
        arguments.append({QStringLiteral("--"), QStringLiteral(":(top)") + filter.sliced(1)});
    }
    if (query.path.isEmpty()) {
        return arguments;
    }
    if (query.first > 0 && query.last >= query.first) {
        arguments.append(
            {QStringLiteral("-s"), QStringLiteral("-L%1,%2:%3").arg(query.first).arg(query.last).arg(query.path)}
        );
        return arguments;
    }
    arguments.append({QStringLiteral("--follow"), QStringLiteral("--"), query.path});
    return arguments;
}

QList<CommitRef> commitsOf(QByteArrayView output)
{
    QList<CommitRef> commits;
    for (const auto record : std::views::split(output, recordSeparator)) {
        if (std::ranges::empty(record)) {
            continue;
        }
        CommitRef commit{commitOf({record.data(), static_cast<qsizetype>(record.size())})};
        if (!commit.hash.isEmpty()) {
            commits.emplace_back(std::move(commit));
        }
    }
    return commits;
}

QList<ChangedFile> changedFilesOf(QByteArrayView output)
{
    QList<QByteArrayView> fields;
    for (const auto field : std::views::split(output, '\0')) {
        fields.emplace_back(field.data(), static_cast<qsizetype>(field.size()));
    }
    QList<ChangedFile> files;
    qsizetype at{0};
    while (at + 1 < fields.size()) {
        const QByteArrayView status{fields.at(at)};
        if (status.isEmpty()) {
            break;
        }
        const QChar letter{QLatin1Char{status.front()}};
        // A rename or copy names where it came from, then where it is.
        if ((letter == u'R' || letter == u'C') && at + 2 < fields.size()) {
            files.append({.path = text(fields.at(at + 2)), .oldPath = text(fields.at(at + 1)), .status = letter});
            at += 3;
            continue;
        }
        files.append({.path = text(fields.at(at + 1)), .oldPath = {}, .status = letter});
        at += 2;
    }
    return files;
}

} // namespace kode::plugins::git
