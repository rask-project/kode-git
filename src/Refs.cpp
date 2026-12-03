#include "Refs.h"

#include <QRegularExpression>

#include <algorithm>
#include <optional>

namespace kode::plugins::git
{

namespace
{

const QString headsPrefix{QStringLiteral("refs/heads/")};
const QString remotesPrefix{QStringLiteral("refs/remotes/")};

// "ahead 1, behind 2", "behind 3", "gone".
void readTrack(QStringView track, BranchRef &branch)
{
    if (track == u"gone") {
        branch.flags |= BranchRef::Gone;
        return;
    }
    static const QRegularExpression count{QStringLiteral(R"((ahead|behind) (\d+))")};
    for (const QRegularExpressionMatch &match : count.globalMatchView(track)) {
        (match.capturedView(1) == u"ahead" ? branch.ahead : branch.behind) = match.capturedView(2).toLongLong();
    }
}

// One line's branch; none for a remote's HEAD or another ref.
std::optional<BranchRef> refOf(QStringView line)
{
    const QList<QStringView> fields{line.split(QChar{0})};
    if (fields.size() < 5) {
        return std::nullopt;
    }
    const QStringView ref{fields.at(1)};
    BranchRef branch{
        .upstream = fields.at(2).toString(),
        .worktree = fields.at(4).toString(),
        .flags = fields.at(0) == u"*" ? BranchRef::Current : 0U,
    };
    if (ref.startsWith(headsPrefix)) {
        branch.name = ref.sliced(headsPrefix.size()).toString();
    } else if (ref.startsWith(remotesPrefix) && !ref.endsWith(u"/HEAD")) {
        branch.name = ref.sliced(remotesPrefix.size()).toString();
        branch.flags |= BranchRef::Remote;
    } else {
        return std::nullopt;
    }
    readTrack(fields.at(3), branch);
    return branch;
}

} // namespace

QString refsFormat()
{
    return QStringLiteral("%(HEAD)%00%(refname)%00%(upstream:short)%00%(upstream:track,nobracket)%00%(worktreepath)");
}

QList<BranchRef> refsOf(QByteArrayView output)
{
    QList<BranchRef> branches;
    const QString text{QString::fromUtf8(output)};
    for (const QStringView line : QStringView{text}.split(u'\n', Qt::SkipEmptyParts)) {
        if (std::optional<BranchRef> branch{refOf(line)}) {
            branches.append(std::move(*branch));
        }
    }
    std::ranges::stable_sort(branches, {}, [](const BranchRef &branch) {
        return branch.current() ? 0 : (branch.remote() ? 2 : 1);
    });
    return branches;
}

} // namespace kode::plugins::git
