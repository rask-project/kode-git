#include "Blame.h"

#include <QDateTime>
#include <QHash>
#include <QUrl>

#include <algorithm>
#include <array>
#include <cmath>
#include <ranges>
#include <string_view>

namespace kode::plugins::git
{

namespace
{

constexpr qsizetype shortHash{40};

// `text`'s parts between `separator`s.
[[nodiscard]] auto parts(QByteArrayView text, char separator)
{
    // A string_view is a view: the parts refer to the text, not to this parameter.
    return std::views::split(std::string_view{text.data(), static_cast<std::size_t>(text.size())}, separator) |
           std::views::transform([](const auto &part) {
               return QByteArrayView{std::ranges::data(part), std::ranges::ssize(part)};
           });
}

[[nodiscard]] bool isHash(QByteArrayView word)
{
    return (word.size() == shortHash || word.size() == 64) && std::ranges::all_of(word, [](char letter) {
               return std::isxdigit(static_cast<unsigned char>(letter)) != 0;
           });
}

// A header line: "<hash> <original line> <final line>[ <lines in the group>]".
struct Header {
    QByteArrayView hash;
    qint64 origin{0};
    qint64 line{0};
};

[[nodiscard]] std::optional<Header> header(QByteArrayView text)
{
    QList<QByteArrayView> words;
    std::ranges::copy(parts(text, ' '), std::back_inserter(words));
    if (words.size() < 3 || words.size() > 4 || !isHash(words.front())) {
        return std::nullopt;
    }
    bool ok{false};
    const qint64 line{words.at(2).toLongLong(&ok)};
    bool originOk{false};
    const qint64 origin{words.at(1).toLongLong(&originOk)};
    if (!ok || !originOk || line < 1 || origin < 1) {
        return std::nullopt;
    }
    return Header{.hash = words.front(), .origin = origin - 1, .line = line - 1};
}

// A commit's field from its line ("author Ann", "author-time 1700000000"…).
void readField(Commit &commit, QByteArrayView text)
{
    const auto field{[&text](QByteArrayView key) -> std::optional<QByteArrayView> {
        if (text.size() <= key.size() || !text.startsWith(key) || text.at(key.size()) != ' ') {
            return std::nullopt;
        }
        return text.sliced(key.size() + 1);
    }};
    if (const auto value{field("author")}) {
        commit.author = QString::fromUtf8(*value);
    } else if (const auto mail{field("author-mail")}) {
        commit.email = QString::fromUtf8(*mail).remove(u'<').remove(u'>');
    } else if (const auto time{field("author-time")}) {
        commit.time = time->toLongLong();
    } else if (const auto summary{field("summary")}) {
        commit.summary = QString::fromUtf8(*summary);
    } else if (const auto path{field("filename")}) {
        commit.path = QString::fromUtf8(*path);
    }
}

} // namespace

bool Commit::uncommitted() const
{
    return std::ranges::all_of(hash, [](QChar letter) { return letter == u'0'; });
}

std::optional<Blame> parseBlame(QByteArrayView porcelain)
{
    Blame blame;
    QHash<QByteArray, qint64> commits;
    qint64 current{-1};
    qint64 line{-1};
    qint64 origin{-1};
    for (const QByteArrayView text : parts(porcelain, '\n')) {
        if (text.isEmpty()) {
            continue;
        }
        if (text.startsWith('\t')) {
            if (current < 0) {
                return std::nullopt;
            }
            // Each line once: a run grows while the commit stays and its lines follow there too.
            BlameRun *const last{blame.runs.isEmpty() ? nullptr : &blame.runs.last()};
            if (last != nullptr && last->commit == current && last->line + last->count == line &&
                last->origin + last->count == origin) {
                ++last->count;
            } else {
                blame.runs.append({.line = line, .count = 1, .commit = current, .origin = origin});
            }
            current = -1;
            continue;
        }
        if (current >= 0) {
            readField(blame.commits[current], text);
            continue;
        }
        const std::optional<Header> found{header(text)};
        if (!found) {
            return std::nullopt;
        }
        const QByteArray hash{found->hash.toByteArray()};
        current = commits.value(hash, -1);
        if (current < 0) {
            current = blame.commits.size();
            commits.insert(hash, current);
            blame.commits.append(
                {.hash = QString::fromLatin1(hash), .author = {}, .email = {}, .summary = {}, .path = {}}
            );
        }
        line = found->line;
        origin = found->origin;
    }
    if (current >= 0) {
        return std::nullopt;
    }
    return blame;
}

QString relativeTime(qint64 then, qint64 now)
{
    // Below `below` seconds, counted in `seconds`.
    struct Unit {
        qint64 below;
        qint64 seconds;
        const char *name;
    };
    constexpr qint64 minute{60};
    constexpr qint64 hour{60 * minute};
    constexpr qint64 day{24 * hour};
    constexpr std::array<Unit, 6> units{{
        {.below = hour, .seconds = minute, .name = "minute"},
        {.below = day, .seconds = hour, .name = "hour"},
        {.below = 14 * day, .seconds = day, .name = "day"},
        {.below = 60 * day, .seconds = 7 * day, .name = "week"},
        {.below = 365 * day, .seconds = 30 * day, .name = "month"},
        {.below = std::numeric_limits<qint64>::max(), .seconds = 365 * day, .name = "year"},
    }};
    const qint64 elapsed{std::max<qint64>(0, now - then)};
    if (elapsed < minute) {
        return QStringLiteral("just now");
    }
    const auto unit{std::ranges::find_if(units, [elapsed](const Unit &limit) { return elapsed < limit.below; })};
    const qint64 count{std::max<qint64>(1, elapsed / unit->seconds)};
    return QStringLiteral("%1 %2%3 ago")
        .arg(count)
        .arg(QLatin1StringView{unit->name})
        .arg(count == 1 ? QString{} : QStringLiteral("s"));
}

QString annotation(const Commit &commit, const QString &email, qint64 now, const QString &format, bool absolute)
{
    if (commit.uncommitted()) {
        return QStringLiteral("You • Uncommitted changes");
    }
    const bool yours{!email.isEmpty() && commit.email.compare(email, Qt::CaseInsensitive) == 0};
    const QString date{QDateTime::fromSecsSinceEpoch(commit.time).toString(QStringLiteral("yyyy-MM-dd"))};
    constexpr qsizetype shortHash{7};
    QString text{format};
    text.replace(QStringLiteral("${author}"), yours ? QStringLiteral("You") : commit.author)
        .replace(QStringLiteral("${ago}"), absolute ? date : relativeTime(commit.time, now))
        .replace(QStringLiteral("${date}"), date)
        .replace(QStringLiteral("${hash}"), commit.hash.first(std::min(commit.hash.size(), shortHash)))
        .replace(QStringLiteral("${summary}"), commit.summary);
    return text;
}

QString columnText(const Commit &commit, const QString &email, qsizetype nameLength)
{
    if (commit.uncommitted()) {
        return QStringLiteral("Uncommitted");
    }
    const bool yours{!email.isEmpty() && commit.email.compare(email, Qt::CaseInsensitive) == 0};
    QString name{yours ? QStringLiteral("You") : commit.author};
    if (name.size() > nameLength) {
        name = name.first(nameLength - 1) + u'…';
    }
    const QString date{QDateTime::fromSecsSinceEpoch(commit.time).toString(QStringLiteral("yyyy-MM-dd"))};
    return date + u' ' + name;
}

namespace
{

// A remote's site and the repository's path there ("github.com", "owner/repo"); empty: unknown.
struct Site {
    QString host;
    QString path;
};

[[nodiscard]] Site siteOf(const QString &remote)
{
    // git@github.com:owner/repo.git, ssh://git@github.com/owner/repo, https://github.com/owner/repo.git
    QString address{remote.trimmed()};
    if (address.endsWith(QStringLiteral(".git"))) {
        address.chop(4);
    }
    Site site;
    if (const QUrl url{address}; url.isValid() && !url.scheme().isEmpty() && !url.host().isEmpty()) {
        site = {.host = url.host(), .path = url.path().mid(1)};
    } else if (const qsizetype colon{address.indexOf(u':')}; colon > 0) {
        site = {.host = address.first(colon).section(u'@', -1), .path = address.sliced(colon + 1)};
    }
    return site.path.isEmpty() ? Site{} : site;
}

} // namespace

QString commitLink(const QString &remote, const QString &hash)
{
    const Site site{siteOf(remote)};
    if (site.host == QStringLiteral("github.com")) {
        return QStringLiteral("https://github.com/%1/commit/%2").arg(site.path, hash);
    }
    if (site.host == QStringLiteral("gitlab.com")) {
        return QStringLiteral("https://gitlab.com/%1/-/commit/%2").arg(site.path, hash);
    }
    if (site.host == QStringLiteral("bitbucket.org")) {
        return QStringLiteral("https://bitbucket.org/%1/commits/%2").arg(site.path, hash);
    }
    return {};
}

QString lineLink(const QString &remote, const QString &hash, const QString &path, qint64 line)
{
    const Site site{siteOf(remote)};
    const QString file{QString::fromUtf8(QUrl::toPercentEncoding(path, "/"))};
    const qint64 number{line + 1};
    if (site.host == QStringLiteral("github.com")) {
        return QStringLiteral("https://github.com/%1/blob/%2/%3#L%4").arg(site.path, hash, file).arg(number);
    }
    if (site.host == QStringLiteral("gitlab.com")) {
        return QStringLiteral("https://gitlab.com/%1/-/blob/%2/%3#L%4").arg(site.path, hash, file).arg(number);
    }
    if (site.host == QStringLiteral("bitbucket.org")) {
        return QStringLiteral("https://bitbucket.org/%1/src/%2/%3#lines-%4").arg(site.path, hash, file).arg(number);
    }
    return {};
}

QList<BlameRun> joinedRuns(const QList<BlameRun> &runs)
{
    QList<BlameRun> joined;
    joined.reserve(runs.size());
    for (const BlameRun &run : runs) {
        if (!joined.isEmpty() && joined.last().commit == run.commit &&
            joined.last().line + joined.last().count == run.line) {
            joined.last().count += run.count;
        } else {
            joined.append(run);
        }
    }
    return joined;
}

namespace
{

// A hunk header's new lines ("@@ -a,b +c,d @@": c - 1, d; d 1 when left out), 0-based.
struct NewLines {
    qint64 first{0};
    qint64 count{0};
};

[[nodiscard]] NewLines newLinesOf(QByteArrayView header)
{
    const qsizetype plus{header.indexOf('+')};
    const qsizetype end{plus < 0 ? -1 : header.indexOf(' ', plus)};
    if (end < 0) {
        return {};
    }
    const QByteArrayView range{header.sliced(plus + 1, end - plus - 1)};
    const qsizetype comma{range.indexOf(',')};
    return {
        .first = (comma < 0 ? range : range.first(comma)).toLongLong() - 1,
        .count = comma < 0 ? 1 : range.sliced(comma + 1).toLongLong(),
    };
}

} // namespace

QString hunkAround(QByteArrayView patch, qint64 line, qsizetype most)
{
    QStringList kept;
    // Where `line` is among the hunk's lines kept.
    qsizetype at{-1};
    qint64 next{0};
    bool inside{false};
    for (const QByteArrayView text : parts(patch, '\n')) {
        if (text.startsWith("@@")) {
            if (inside) {
                break;
            }
            const NewLines lines{newLinesOf(text)};
            inside = line >= lines.first && line < lines.first + lines.count;
            next = lines.first;
            continue;
        }
        if (!inside || !(text.startsWith('+') || text.startsWith('-'))) {
            continue;
        }
        if (text.startsWith('+')) {
            if (next == line) {
                at = kept.size();
            }
            ++next;
        }
        kept.append(QString::fromUtf8(text));
    }
    // A window of the hunk around the line.
    const qsizetype start{std::clamp<qsizetype>(at - (most / 2), 0, std::max<qsizetype>(0, kept.size() - most))};
    return kept.sliced(start, std::min(most, kept.size() - start)).join(u'\n');
}

QString ageColor(qint64 time, qint64 oldest, qint64 newest)
{
    // From a cold blue to a warm orange.
    constexpr std::array<qint32, 3> cold{0x5e, 0x7c, 0xe2};
    constexpr std::array<qint32, 3> warm{0xff, 0x9f, 0x0a};
    const qreal age{newest > oldest ? static_cast<qreal>(time - oldest) / static_cast<qreal>(newest - oldest) : 1.0};
    const qreal mix{std::clamp(age, 0.0, 1.0)};
    QString color{QStringLiteral("#")};
    for (std::size_t channel{0}; channel < cold.size(); ++channel) {
        const auto value{
            static_cast<qint32>(std::lround(cold.at(channel) + ((warm.at(channel) - cold.at(channel)) * mix)))
        };
        color += QStringLiteral("%1").arg(value, 2, 16, QLatin1Char{'0'});
    }
    return color;
}

} // namespace kode::plugins::git
