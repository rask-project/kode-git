#include "Status.h"

#include <ranges>

namespace kode::plugins::git
{

namespace
{

constexpr qsizetype shortHash{7};

// A header's value ("# branch.head main" → "main"), else nothing.
[[nodiscard]] std::optional<QByteArrayView> value(QByteArrayView line, QByteArrayView key)
{
    const QByteArrayView prefix{"# "};
    if (!line.startsWith(prefix) || !line.sliced(prefix.size()).startsWith(key)) {
        return std::nullopt;
    }
    const QByteArrayView rest{line.sliced(prefix.size() + key.size())};
    return rest.startsWith(' ') ? std::optional{rest.sliced(1)} : std::nullopt;
}

void readHeader(Branch &branch, QString &oid, QByteArrayView line)
{
    if (const auto head{value(line, "branch.head")}) {
        branch.name = QString::fromUtf8(*head);
    } else if (const auto commit{value(line, "branch.oid")}) {
        oid = QString::fromLatin1(*commit);
    } else if (value(line, "branch.upstream")) {
        branch.flags |= Branch::HasUpstream;
    } else if (const auto counts{value(line, "branch.ab")}) {
        // "+1 -2"
        const qsizetype space{counts->indexOf(' ')};
        if (space > 1) {
            branch.ahead = counts->sliced(1, space - 1).toLongLong();
            branch.behind = counts->sliced(space + 2).toLongLong();
        }
    }
}

} // namespace

Branch parseBranch(QByteArrayView porcelain)
{
    Branch branch;
    QString oid;
    for (const auto &part : std::views::split(porcelain, '\n')) {
        const QByteArrayView line{std::ranges::data(part), std::ranges::ssize(part)};
        if (line.isEmpty()) {
            continue;
        }
        if (line.startsWith('#')) {
            readHeader(branch, oid, line);
        } else {
            branch.flags |= Branch::HasChanges;
        }
    }
    if (branch.name == QStringLiteral("(detached)")) {
        branch.flags |= Branch::Detached;
        branch.name = oid.first(std::min(shortHash, oid.size()));
    }
    return branch;
}

} // namespace kode::plugins::git
