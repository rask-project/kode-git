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

namespace
{

// One attribute ("branch refs/heads/main", "locked reason") into `worktree`.
void readAttribute(QStringView field, WorktreeRef &worktree)
{
    const qsizetype space{field.indexOf(u' ')};
    const QStringView name{space < 0 ? field : field.first(space)};
    const QStringView value{space < 0 ? QStringView{} : field.sliced(space + 1)};
    if (name == u"worktree") {
        worktree.path = value.toString();
    } else if (name == u"HEAD") {
        worktree.head = value.toString();
    } else if (name == u"branch") {
        worktree.branch =
            value.startsWith(headsPrefix) ? value.sliced(headsPrefix.size()).toString() : value.toString();
    } else if (name == u"detached") {
        worktree.flags |= WorktreeRef::Detached;
    } else if (name == u"bare") {
        worktree.flags |= WorktreeRef::Bare;
    } else if (name == u"locked") {
        worktree.flags |= WorktreeRef::Locked;
        worktree.lockReason = value.toString();
    } else if (name == u"prunable") {
        worktree.flags |= WorktreeRef::Missing;
    }
}

} // namespace

QList<WorktreeRef> worktreesOf(QByteArrayView output)
{
    QList<WorktreeRef> worktrees;
    const QString text{QString::fromUtf8(output)};
    WorktreeRef worktree;
    // Attributes end with a NUL; a record with an empty one.
    for (const QStringView field : QStringView{text}.split(QChar{0})) {
        if (!field.isEmpty()) {
            readAttribute(field, worktree);
            continue;
        }
        if (!worktree.path.isEmpty()) {
            if (worktrees.isEmpty()) {
                worktree.flags |= WorktreeRef::Main;
            }
            if ((worktree.flags & WorktreeRef::Bare) == 0U) {
                worktrees.append(std::move(worktree));
            }
        }
        worktree = {};
    }
    return worktrees;
}

QString worktreeFolder(const QString &root, const QString &branch)
{
    const QString repository{root.endsWith(u'/') ? root.chopped(1) : root};
    const qsizetype slash{repository.lastIndexOf(u'/')};
    QString name{branch};
    name.replace(u'/', u'-');
    return repository.left(slash + 1) + repository.sliced(slash + 1) + QStringLiteral("-worktrees/") + name;
}

QStringList worktreeAddArguments(WorktreeBranch kind, const QString &name, const QString &folder, const QString &start)
{
    QStringList arguments{QStringLiteral("worktree"), QStringLiteral("add")};
    switch (kind) {
    case WorktreeBranch::New:
        arguments.append({QStringLiteral("-b"), name, folder});
        if (!start.isEmpty()) {
            arguments.append(start);
        }
        break;
    case WorktreeBranch::Local:
        arguments.append({folder, name});
        break;
    case WorktreeBranch::Remote:
        arguments.append({QStringLiteral("--track"), QStringLiteral("-b"), name.section(u'/', 1), folder, name});
        break;
    }
    return arguments;
}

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
