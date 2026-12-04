#include "Status.h"

#include <optional>
#include <ranges>
#include <string_view>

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

// The path after `fields` space-separated fields.
[[nodiscard]] QString pathAfter(QByteArrayView record, qsizetype fields)
{
    qsizetype at{0};
    for (qsizetype field{0}; field < fields && at >= 0; ++field) {
        at = record.indexOf(' ', at);
        at = at < 0 ? -1 : at + 1;
    }
    return at < 0 ? QString{} : QString::fromUtf8(record.sliced(at));
}

// "XY": the work tree's change first, else the index's.
[[nodiscard]] FileState::Kind kindOf(char staged, char worked)
{
    const char change{worked != '.' ? worked : staged};
    switch (change) {
    case 'A':
        return FileState::Kind::Added;
    case 'D':
        return FileState::Kind::Deleted;
    case 'R':
    case 'C':
        return FileState::Kind::Renamed;
    default:
        return FileState::Kind::Modified;
    }
}

// One record; std::nullopt for a header or what is not a file.
[[nodiscard]] std::optional<FileState> fileOf(QByteArrayView record)
{
    constexpr qsizetype ordinaryFields{8};
    constexpr qsizetype renamedFields{9};
    constexpr qsizetype unmergedFields{10};
    if (record.size() < 3) {
        return std::nullopt;
    }
    switch (record.at(0)) {
    case '1':
        return FileState{
            .path = pathAfter(record, ordinaryFields),
            .kind = kindOf(record.at(2), record.at(3)),
            .staged = record.at(2),
            .unstaged = record.at(3),
        };
    case '2':
        return FileState{
            .path = pathAfter(record, renamedFields),
            .kind = kindOf(record.at(2), record.at(3)),
            .staged = record.at(2),
            .unstaged = record.at(3),
        };
    case 'u':
        return FileState{
            .path = pathAfter(record, unmergedFields),
            .kind = FileState::Kind::Conflicted,
            .staged = record.at(2),
            .unstaged = record.at(3),
        };
    case '?':
        return FileState{
            .path = QString::fromUtf8(record.sliced(2)),
            .kind = FileState::Kind::Untracked,
            .staged = '?',
            .unstaged = '?',
        };
    case '!':
        return FileState{
            .path = QString::fromUtf8(record.sliced(2)),
            .kind = FileState::Kind::Ignored,
            .staged = '!',
            .unstaged = '!',
        };
    default:
        return std::nullopt;
    }
}

} // namespace

Status parseStatus(QByteArrayView porcelain)
{
    Status status;
    QString oid;
    // A rename's record is followed by its original path's: not a record.
    bool original{false};
    for (const auto &part :
         std::views::split(std::string_view{porcelain.data(), static_cast<std::size_t>(porcelain.size())}, '\0')) {
        const QByteArrayView record{std::ranges::data(part), std::ranges::ssize(part)};
        if (std::exchange(original, false) || record.isEmpty()) {
            continue;
        }
        if (record.startsWith('#')) {
            readHeader(status.branch, oid, record);
            continue;
        }
        std::optional<FileState> file{fileOf(record)};
        if (!file || file->path.isEmpty()) {
            continue;
        }
        original = record.startsWith('2');
        if (file->kind != FileState::Kind::Ignored) {
            status.branch.flags |= Branch::HasChanges;
        }
        status.files.append(std::move(*file));
    }
    if (oid == QStringLiteral("(initial)")) {
        status.branch.flags |= Branch::NoCommits;
    }
    if (status.branch.name == QStringLiteral("(detached)")) {
        status.branch.flags |= Branch::Detached;
        status.branch.name = oid.first(std::min(shortHash, oid.size()));
    }
    return status;
}

Look lookOf(FileState::Kind kind)
{
    switch (kind) {
    case FileState::Kind::Modified:
        return {.letter = QStringLiteral("M"), .color = QStringLiteral("#d29922")};
    case FileState::Kind::Added:
        return {.letter = QStringLiteral("A"), .color = QStringLiteral("#3fb950")};
    case FileState::Kind::Deleted:
        return {.letter = QStringLiteral("D"), .color = QStringLiteral("#f85149")};
    case FileState::Kind::Renamed:
        return {.letter = QStringLiteral("R"), .color = QStringLiteral("#3fb950")};
    case FileState::Kind::Untracked:
        return {.letter = QStringLiteral("U"), .color = QStringLiteral("#3fb950")};
    case FileState::Kind::Conflicted:
        return {.letter = QStringLiteral("!"), .color = QStringLiteral("#f85149")};
    case FileState::Kind::Ignored:
        return {};
    }
    return {};
}

QVersionNumber gitVersionOf(QByteArrayView output)
{
    constexpr QByteArrayView prefix{"git version "};
    const QByteArrayView text{output.trimmed()};
    if (!text.startsWith(prefix)) {
        return {};
    }
    return QVersionNumber::fromString(QString::fromLatin1(text.sliced(prefix.size())));
}

} // namespace kode::plugins::git
