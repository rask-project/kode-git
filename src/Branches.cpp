#include "Branches.h"

#include "Events.h"

#include <Kode/Sdk/Workspace.h>

#include <QGuiApplication>
#include <QVariantMap>

#include <algorithm>
#include <ranges>

namespace kode::plugins::git
{

namespace
{

} // namespace

Branches::Branches(QObject *parent) : QAbstractListModel{parent}
{
    connect(&Remotes::shared(), &Remotes::failed, this, [this](const QObject *requester, const QString &message) {
        if (requester == this) {
            emit failed(message);
        }
    });
    m_refresh.setSingleShot(true);
    m_refresh.setInterval(100);
    connect(&m_refresh, &QTimer::timeout, this, &Branches::read);
    connect(&Events::shared(), &Events::indexChanged, &m_refresh, qOverload<>(&QTimer::start));
    connect(&Events::shared(), &Events::headChanged, &m_refresh, qOverload<>(&QTimer::start));
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive) {
            m_refresh.start();
        }
    });
}

void Branches::setRoot(const QUrl &root)
{
    if (root == m_root) {
        return;
    }
    m_root = root;
    beginResetModel();
    m_branches.clear();
    m_localCount = 0;
    m_ready = 0U;
    endResetModel();
    emit rootChanged();
    emit changed();
    m_refresh.start();
}

void Branches::setRemotesShown(bool shown)
{
    if (shown == remotesShown()) {
        return;
    }
    // After the title row.
    const auto first{static_cast<qint32>(m_localCount) + 1};
    const auto last{static_cast<qint32>(m_branches.size())};
    if (first <= last) {
        shown ? beginInsertRows({}, first, last) : beginRemoveRows({}, first, last);
    }
    m_remotesShown = shown ? 1U : 0U;
    if (first <= last) {
        shown ? endInsertRows() : endRemoveRows();
    }
    emit changed();
}

QStringList Branches::localNames() const
{
    QStringList names;
    names.reserve(m_localCount);
    for (const BranchRef &branch : m_branches | std::views::take(m_localCount)) {
        names.append(branch.name);
    }
    return names;
}

qint32 Branches::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    const qint64 remotes{remoteCount()};
    return static_cast<qint32>(m_localCount + (remotes > 0 ? 1 + (remotesShown() ? remotes : 0) : 0));
}

const BranchRef *Branches::branchAt(qint32 row) const
{
    if (row < m_localCount) {
        return &m_branches.at(row);
    }
    return row > m_localCount ? &m_branches.at(row - 1) : nullptr;
}

QVariant Branches::data(const QModelIndex &index, qint32 role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    // The title row: an empty branch's values.
    static const BranchRef title{};
    const BranchRef *const found{branchAt(index.row())};
    const BranchRef &branch{found != nullptr ? *found : title};
    switch (role) {
    case IsTitleRole:
        return found == nullptr;
    case NameRole:
        return branch.name;
    case UpstreamRole:
        return branch.upstream;
    case WorktreeRole:
        return branch.worktree;
    case AheadRole:
        return branch.ahead;
    case BehindRole:
        return branch.behind;
    case CurrentRole:
        return branch.current();
    case RemoteRole:
        return branch.remote();
    case GoneRole:
        return (branch.flags & BranchRef::Gone) != 0U;
    default:
        return {};
    }
}

QHash<qint32, QByteArray> Branches::roleNames() const
{
    return {
        {NameRole, "name"},
        {UpstreamRole, "upstream"},
        {WorktreeRole, "worktree"},
        {AheadRole, "ahead"},
        {BehindRole, "behind"},
        {CurrentRole, "current"},
        {RemoteRole, "remote"},
        {GoneRole, "gone"},
        {IsTitleRole, "isTitle"},
    };
}

void Branches::read()
{
    if (m_root.isEmpty()) {
        return;
    }
    // One read at a time: another asked meanwhile follows it.
    if (m_reading != 0U) {
        m_reading = 2U;
        return;
    }
    m_reading = 1U;
    const QUrl root{m_root};
    m_git.run(
        root,
        {QStringLiteral("for-each-ref"),
         QStringLiteral("--format=") + refsFormat(),
         QStringLiteral("refs/heads"),
         QStringLiteral("refs/remotes")},
        {},
        [this, root](const Git::Result &result) {
            const bool again{m_reading == 2U || root != m_root};
            m_reading = 0U;
            if (root == m_root) {
                beginResetModel();
                m_branches = result.ok() ? refsOf(result.output) : QList<BranchRef>{};
                m_localCount =
                    std::ranges::count_if(m_branches, [](const BranchRef &branch) { return !branch.remote(); });
                m_ready = 1U;
                endResetModel();
                emit changed();
                // HEAD moved: the comparison against it read again, closed once it is the branch compared.
                if (!m_compared.isEmpty()) {
                    const auto checkedOut{std::ranges::find_if(m_branches, &BranchRef::current)};
                    compareWithCurrent(
                        checkedOut != m_branches.end() && checkedOut->name == m_compared ? QString{} : m_compared
                    );
                }
            }
            if (again) {
                read();
            }
        }
    );
}

void Branches::run(const QStringList &arguments, const QString &unmerged, const QString &switching)
{
    if (m_root.isEmpty()) {
        return;
    }
    m_git.runMerging(m_root, arguments, [this, unmerged, switching](const Git::Result &result) {
        // Every view of the repository reads it again.
        emit Events::shared().headChanged();
        emit Events::shared().indexChanged();
        // Conflicts are resolved in place (the operation's bar).
        if (result.ok() || stoppedOnConflicts(result)) {
            return;
        }
        const QString message{messageOf(result)};
        if (!unmerged.isEmpty() && message.contains(u"not fully merged")) {
            emit notMerged(unmerged);
            return;
        }
        if (!switching.isEmpty() && message.contains(u"would be overwritten")) {
            emit changesInTheWay(switching);
            return;
        }
        emit failed(message);
    });
}

QStringList Branches::switchArguments(const QString &name) const
{
    const auto found{std::ranges::find(m_branches, name, &BranchRef::name)};
    const bool remote{found != m_branches.end() && found->remote()};
    const QString local{remote ? name.section(u'/', 1) : name};
    const bool exists{std::ranges::any_of(m_branches, [&local](const BranchRef &branch) {
        return !branch.remote() && branch.name == local;
    })};
    // A remote's branch without a local one: made to track it.
    return remote && !exists ? QStringList{QStringLiteral("switch"), QStringLiteral("--track"), name}
                             : QStringList{QStringLiteral("switch"), local};
}

void Branches::switchTo(const QString &name)
{
    run(switchArguments(name), {}, name);
}

void Branches::switchWithStash(const QString &name)
{
    if (m_root.isEmpty()) {
        return;
    }
    const QStringList switching{switchArguments(name)};
    const QStringList stash{
        QStringLiteral("stash"),
        QStringLiteral("push"),
        QStringLiteral("--include-untracked"),
        QStringLiteral("--message"),
        tr("Switching to %1").arg(name),
    };
    m_git.run(m_root, stash, {}, [this, switching](const Git::Result &stashed) {
        if (!stashed.ok()) {
            emit failed(messageOf(stashed));
            return;
        }
        m_git.run(m_root, switching, {}, [this](const Git::Result &switched) {
            // Switched or not, the changes come back (to the branch left, when the switch failed).
            const QString refused{switched.ok() ? QString{} : messageOf(switched)};
            m_git.runMerging(
                m_root,
                {QStringLiteral("stash"), QStringLiteral("pop")},
                [this, refused](const Git::Result &popped) {
                    emit Events::shared().headChanged();
                    emit Events::shared().indexChanged();
                    if (!refused.isEmpty()) {
                        emit failed(refused);
                    } else if (stoppedOnConflicts(popped)) {
                        emit failed(tr("The changes brought along conflict with this branch: resolve the conflicts "
                                       "in Merge Changes. They are kept in the stash too."));
                    } else if (!popped.ok()) {
                        emit failed(messageOf(popped));
                    }
                }
            );
        });
    });
}

void Branches::merge(const QString &name)
{
    run({QStringLiteral("merge"), QStringLiteral("--no-edit"), name});
}

void Branches::rebaseOnto(const QString &name)
{
    run({QStringLiteral("rebase"), name});
}

QVariantList Branches::comparedFiles() const
{
    QVariantList files;
    files.reserve(m_comparedFiles.size());
    for (const ChangedFile &file : m_comparedFiles) {
        files.append(QVariantMap{
            {QStringLiteral("path"), file.path},
            {QStringLiteral("oldPath"), file.oldPath},
            {QStringLiteral("status"), QString{file.status}}
        });
    }
    return files;
}

void Branches::compareWithCurrent(const QString &name)
{
    m_compared = name;
    m_comparedFiles.clear();
    m_comparing = name.isEmpty() ? 0U : 1U;
    emit comparisonChanged();
    if (name.isEmpty() || m_root.isEmpty()) {
        return;
    }
    m_git.run(
        m_root,
        {QStringLiteral("diff"),
         QStringLiteral("--name-status"),
         QStringLiteral("-z"),
         QStringLiteral("-M"),
         QStringLiteral("HEAD"),
         name,
         QStringLiteral("--")},
        {},
        [this, name](const Git::Result &result) {
            if (name != m_compared) {
                return;
            }
            m_comparing = 0U;
            m_comparedFiles = result.ok() ? changedFilesOf(result.output) : QList<ChangedFile>{};
            emit comparisonChanged();
            if (!result.ok()) {
                emit failed(messageOf(result));
            }
        }
    );
}

void Branches::compareFile(const QString &path, const QString &oldPath, const QString &status)
{
    if (m_compared.isEmpty()) {
        return;
    }
    const auto checkedOut{std::ranges::find_if(m_branches, &BranchRef::current)};
    const QString current{checkedOut != m_branches.end() ? checkedOut->name : QStringLiteral("HEAD")};
    const QStringList titles{current, m_compared};
    // HEAD's side: where it was before a rename; none for a file the other branch added.
    const QString before{
        status == QLatin1String{"A"} ? QString{} : QStringLiteral("HEAD:") + (oldPath.isEmpty() ? path : oldPath)
    };
    const QString after{status == QLatin1String{"D"} ? QString{} : m_compared + u':' + path};
    const QUrl file{urlOf(path)};
    const auto show{[this](const QString &object, Git::Done done) {
        if (object.isEmpty()) {
            done({.output = {}, .error = {}, .exitCode = 1});
            return;
        }
        m_git.run(m_root, {QStringLiteral("show"), object}, {}, std::move(done));
    }};
    show(before, [show, after, file, titles](const Git::Result &beforeText) {
        const QString beforeBlob{beforeText.ok() ? QString::fromUtf8(beforeText.output) : QString{}};
        show(after, [beforeBlob, file, titles](const Git::Result &afterText) {
            if (sdk::Workspace *const workspace{sdk::Workspace::shared()}) {
                workspace->compare(
                    file,
                    beforeBlob,
                    afterText.ok() ? QString::fromUtf8(afterText.output) : QString{},
                    titles
                );
            }
        });
    });
}

QUrl Branches::urlOf(const QString &path) const
{
    QUrl url{m_root};
    url.setPath(m_root.path() + u'/' + path);
    return url;
}

void Branches::create(const QString &name, const QString &from)
{
    QStringList arguments{QStringLiteral("switch"), QStringLiteral("--create"), name.trimmed()};
    if (!from.isEmpty()) {
        arguments.append(from);
    }
    run(arguments);
}

void Branches::rename(const QString &name, const QString &newName)
{
    run({QStringLiteral("branch"), QStringLiteral("--move"), name, newName.trimmed()});
}

void Branches::setUpstream(const QString &name, const QString &upstream)
{
    const QString trimmed{upstream.trimmed()};
    run(trimmed.isEmpty()
            ? QStringList{QStringLiteral("branch"), QStringLiteral("--unset-upstream"), name}
            : QStringList{QStringLiteral("branch"), QStringLiteral("--set-upstream-to=") + trimmed, name});
}

const BranchRef *Branches::localBranch(const QString &name) const
{
    const auto found{std::ranges::find_if(m_branches, [&name](const BranchRef &branch) {
        return !branch.remote() && branch.name == name;
    })};
    return found != m_branches.end() ? &*found : nullptr;
}

void Branches::runRemote(const QString &name, Remotes::Action action)
{
    const BranchRef *const branch{localBranch(name)};
    if (branch == nullptr) {
        return;
    }
    // Checked out here or in another worktree (where git will not fetch into it): as there.
    if (branch->current() || !branch->worktree.isEmpty()) {
        QUrl root{m_root};
        if (!branch->current()) {
            root.setPath(branch->worktree);
        }
        Remotes::shared().run(
            this,
            root,
            {.name = branch->name,
             .ahead = branch->ahead,
             .behind = branch->behind,
             .flags = branch->upstream.isEmpty() ? 0U : Branch::HasUpstream},
            action
        );
        return;
    }
    Remotes::shared().runBranch(this, m_root, branch->name, branch->upstream, action);
}

void Branches::pull(const QString &name)
{
    runRemote(name, Remotes::Action::Pull);
}

void Branches::push(const QString &name)
{
    runRemote(name, Remotes::Action::Push);
}

void Branches::openWorktree(const QString &name) const
{
    const BranchRef *const branch{localBranch(name)};
    sdk::Workspace *const workspace{sdk::Workspace::shared()};
    if (branch == nullptr || branch->worktree.isEmpty() || workspace == nullptr) {
        return;
    }
    QUrl folder{m_root};
    folder.setPath(branch->worktree);
    workspace->openFolder(folder);
}

void Branches::remove(const QString &name, bool force)
{
    run({QStringLiteral("branch"), force ? QStringLiteral("-D") : QStringLiteral("-d"), name},
        force ? QString{} : name);
}

} // namespace kode::plugins::git
