#include "Branches.h"

#include "Events.h"

#include <QGuiApplication>

#include <algorithm>
#include <ranges>

namespace kode::plugins::git
{

namespace
{

[[nodiscard]] QString messageOf(const Git::Result &result)
{
    const QString error{result.error.trimmed()};
    return error.isEmpty() ? QString::fromUtf8(result.output).trimmed() : error;
}

} // namespace

Branches::Branches(QObject *parent) : QAbstractListModel{parent}
{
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
            }
            if (again) {
                read();
            }
        }
    );
}

void Branches::run(const QStringList &arguments, const QString &unmerged)
{
    if (m_root.isEmpty()) {
        return;
    }
    m_git.run(m_root, arguments, {}, [this, unmerged](const Git::Result &result) {
        // Every view of the repository reads it again.
        emit Events::shared().headChanged();
        if (result.ok()) {
            return;
        }
        const QString message{messageOf(result)};
        if (!unmerged.isEmpty() && message.contains(u"not fully merged")) {
            emit notMerged(unmerged);
            return;
        }
        emit failed(message);
    });
}

void Branches::switchTo(const QString &name)
{
    const auto found{std::ranges::find(m_branches, name, &BranchRef::name)};
    const bool remote{found != m_branches.end() && found->remote()};
    const QString local{remote ? name.section(u'/', 1) : name};
    const bool exists{std::ranges::any_of(m_branches, [&local](const BranchRef &branch) {
        return !branch.remote() && branch.name == local;
    })};
    // A remote's branch without a local one: made to track it.
    run(remote && !exists ? QStringList{QStringLiteral("switch"), QStringLiteral("--track"), name}
                          : QStringList{QStringLiteral("switch"), local});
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

void Branches::remove(const QString &name, bool force)
{
    run({QStringLiteral("branch"), force ? QStringLiteral("-D") : QStringLiteral("-d"), name},
        force ? QString{} : name);
}

} // namespace kode::plugins::git
