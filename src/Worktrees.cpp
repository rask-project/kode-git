#include "Worktrees.h"

#include "Events.h"
#include "Options.h"

#include <Kode/Sdk/DocumentRef.h>
#include <Kode/Sdk/Files.h>
#include <Kode/Sdk/Workspace.h>

#include <QClipboard>
#include <QDir>
#include <QGuiApplication>
#include <QProcess>

#include <algorithm>
#include <ranges>
#include <utility>

namespace kode::plugins::git
{

namespace
{

[[nodiscard]] QString withoutSlash(QString path)
{
    if (path.size() > 1 && path.endsWith(u'/')) {
        path.chop(1);
    }
    return path;
}

} // namespace

Worktrees::Worktrees(QObject *parent) : QAbstractListModel{parent}
{
    m_refresh.setSingleShot(true);
    m_refresh.setInterval(100);
    connect(&m_refresh, &QTimer::timeout, this, &Worktrees::read);
    connect(&Events::shared(), &Events::indexChanged, &m_refresh, qOverload<>(&QTimer::start));
    connect(&Events::shared(), &Events::headChanged, &m_refresh, qOverload<>(&QTimer::start));
    connect(&Remotes::shared(), &Remotes::activityChanged, this, &Worktrees::activityChanged);
    connect(&Remotes::shared(), &Remotes::failed, this, [this](const QObject *requester, const QString &message) {
        if (requester != this) {
            return;
        }
        // Sync All tells its failures in its summary.
        if (!m_syncing.isEmpty()) {
            m_syncFailed.append(m_syncing.section(u'/', -1) + QStringLiteral(": ") + message);
            return;
        }
        emit failed(message);
    });
    if (const sdk::Workspace *const workspace{sdk::Workspace::shared()}) {
        connect(workspace, &sdk::Workspace::folderClosed, this, &Worktrees::folderClosed);
    }
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive) {
            m_refresh.start();
        }
    });
}

void Worktrees::setRoot(const QUrl &root)
{
    if (root == m_root) {
        return;
    }
    m_root = root;
    beginResetModel();
    m_rows.clear();
    endResetModel();
    emit rootChanged();
    emit changed();
    m_refresh.start();
}

qint64 Worktrees::missingCount() const noexcept
{
    return std::ranges::count_if(m_rows, [](const Row &row) { return row.worktree.missing(); });
}

qint32 Worktrees::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<qint32>(m_rows.size());
}

QVariant Worktrees::data(const QModelIndex &index, qint32 role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const Row &row{m_rows.at(index.row())};
    const WorktreeRef &worktree{row.worktree};
    switch (role) {
    case PathRole:
        return worktree.path;
    case NameRole:
        return worktree.path.section(u'/', -1);
    case BranchRole:
        return worktree.branch.isEmpty() ? worktree.head.left(7) : worktree.branch;
    case AheadRole:
        return row.status.ahead;
    case BehindRole:
        return row.status.behind;
    case ChangedRole:
        return row.status.hasChanges();
    case CurrentRole:
        return withoutSlash(worktree.path) == withoutSlash(m_root.path());
    case MainRole:
        return worktree.main();
    case LockedRole:
        return worktree.locked();
    case LockReasonRole:
        return worktree.lockReason;
    case MissingRole:
        return worktree.missing();
    case HasUpstreamRole:
        return row.status.hasUpstream();
    case BusyRole:
        return !Remotes::shared().activity(urlOf(worktree.path)).isEmpty();
    case BaseRole:
        return baseOf(row);
    default:
        return {};
    }
}

QHash<qint32, QByteArray> Worktrees::roleNames() const
{
    return {
        {PathRole, "path"},
        {NameRole, "name"},
        {BranchRole, "branch"},
        {AheadRole, "ahead"},
        {BehindRole, "behind"},
        {ChangedRole, "changed"},
        {CurrentRole, "current"},
        {MainRole, "main"},
        {LockedRole, "locked"},
        {LockReasonRole, "lockReason"},
        {MissingRole, "missing"},
        {HasUpstreamRole, "hasUpstream"},
        {BusyRole, "busy"},
        {BaseRole, "base"},
    };
}

void Worktrees::read()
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
        {QStringLiteral("worktree"), QStringLiteral("list"), QStringLiteral("--porcelain"), QStringLiteral("-z")},
        {},
        [this, root](const Git::Result &result) {
            const bool again{m_reading == 2U || root != m_root};
            m_reading = 0U;
            if (root == m_root) {
                ++m_generation;
                beginResetModel();
                m_rows.clear();
                for (WorktreeRef &worktree : result.ok() ? worktreesOf(result.output) : QList<WorktreeRef>{}) {
                    m_rows.append({.worktree = std::move(worktree), .status = {}});
                }
                endResetModel();
                emit changed();
                for (qint32 row{0}; row < m_rows.size(); ++row) {
                    readStatus(row);
                }
                readBases();
                // Switch Branch's list.
                readBranches();
            }
            if (again) {
                read();
            }
        }
    );
}

void Worktrees::readBases()
{
    const quint32 generation{m_generation};
    m_git.run(
        m_root,
        {QStringLiteral("config"),
         QStringLiteral("-z"),
         QStringLiteral("--get-regexp"),
         QStringLiteral("^branch\\..*\\.kodebase$")},
        {},
        [this, generation](const Git::Result &result) {
            if (generation != m_generation) {
                return;
            }
            // Each "branch.<name>.kodebase\n<base>", NUL-separated (none: exit code 1).
            m_bases.clear();
            for (const QByteArrayView entry : QByteArrayView{result.output} | std::views::split('\0')) {
                const QString text{QString::fromUtf8(entry)};
                const qsizetype newline{text.indexOf(u'\n')};
                const QString key{text.first(std::max<qsizetype>(newline, 0))};
                if (newline < 0 || !key.startsWith(u"branch.") || !key.endsWith(u".kodebase")) {
                    continue;
                }
                m_bases.insert(key.sliced(7, key.size() - 7 - 9), text.sliced(newline + 1));
            }
            if (!m_rows.isEmpty()) {
                emit dataChanged(index(0), index(static_cast<qint32>(m_rows.size()) - 1), {BaseRole});
            }
        }
    );
}

QString Worktrees::baseOf(const Row &row) const
{
    if (row.worktree.main() || row.worktree.branch.isEmpty() || m_rows.isEmpty()) {
        return {};
    }
    const QString main{m_rows.constFirst().worktree.branch};
    return m_bases.value(row.worktree.branch, main == row.worktree.branch ? QString{} : main);
}

const Worktrees::Row *Worktrees::rowAt(const QString &path) const
{
    const auto found{std::ranges::find_if(m_rows, [&path](const Row &row) { return row.worktree.path == path; })};
    return found != m_rows.end() && !found->worktree.missing() ? &*found : nullptr;
}

void Worktrees::runIn(const QString &path, const QStringList &arguments, const QString &merged)
{
    m_git.runMerging(urlOf(path), arguments, [this, path, merged](const Git::Result &result) {
        emit Events::shared().headChanged();
        emit Events::shared().indexChanged();
        if (stoppedOnConflicts(result)) {
            emit conflictsIn(path);
        } else if (!result.ok()) {
            emit failed(messageOf(result));
        } else if (!merged.isEmpty()) {
            emit mergedIntoBase(merged);
        }
        emit finished();
    });
}

void Worktrees::updateFromBase(const QString &path)
{
    const Row *const row{rowAt(path)};
    const QString base{row != nullptr ? baseOf(*row) : QString{}};
    if (base.isEmpty()) {
        return;
    }
    // The base brought up to its upstream first (fast-forward only), so the remote's commits come too.
    m_git.run(
        urlOf(path),
        {QStringLiteral("for-each-ref"),
         QStringLiteral("--format=%(upstream:remotename)%00%(upstream:remoteref)"),
         QStringLiteral("refs/heads/") + base},
        {},
        [this, path, base](const Git::Result &result) {
            const QList<QByteArray> upstream{result.output.trimmed().split('\0')};
            if (!result.ok() || upstream.size() != 2 || upstream.front().isEmpty()) {
                mergeBase(path, base);
                return;
            }
            fastForwardBase(path, base, QString::fromUtf8(upstream.front()), QString::fromUtf8(upstream.back()));
        }
    );
}

void Worktrees::fastForwardBase(const QString &path, const QString &base, const QString &remote, const QString &ref)
{
    const auto checkedOut{std::ranges::find_if(m_rows, [&base](const Row &each) {
        return each.worktree.branch == base && !each.worktree.missing();
    })};
    // Not moved (offline, diverged, a merge under way there): the base as it is here; Git Output tells why.
    const auto then{[this, path, base](const Git::Result & /*result*/) { mergeBase(path, base); }};
    if (checkedOut == m_rows.end()) {
        // Checked out nowhere: the fetch moves it (refused unless it fast-forwards).
        m_git.run(
            urlOf(path),
            {QStringLiteral("fetch"), remote, ref + u':' + QStringLiteral("refs/heads/") + base},
            {},
            then
        );
        return;
    }
    const QString where{checkedOut->worktree.path};
    m_git.run(urlOf(path), {QStringLiteral("fetch"), remote}, {}, [this, where, then](const Git::Result &fetched) {
        if (!fetched.ok()) {
            then(fetched);
            return;
        }
        m_git.run(
            urlOf(where),
            {QStringLiteral("merge"), QStringLiteral("--ff-only"), QStringLiteral("@{upstream}")},
            {},
            then
        );
    });
}

void Worktrees::mergeBase(const QString &path, const QString &base)
{
    runIn(
        path,
        Options::shared().updateByRebase() ? QStringList{QStringLiteral("rebase"), base}
                                           : QStringList{QStringLiteral("merge"), QStringLiteral("--no-edit"), base}
    );
}

void Worktrees::mergeIntoBase(const QString &path, bool squash)
{
    const Row *const row{rowAt(path)};
    const QString base{row != nullptr ? baseOf(*row) : QString{}};
    if (base.isEmpty()) {
        return;
    }
    const auto target{std::ranges::find_if(m_rows, [&base](const Row &each) {
        return each.worktree.branch == base && !each.worktree.missing();
    })};
    if (target == m_rows.end()) {
        emit failed(tr("“%1” is not checked out in any worktree: check it out somewhere to merge into it.").arg(base));
        return;
    }
    if (!squash) {
        runIn(
            target->worktree.path,
            {QStringLiteral("merge"), QStringLiteral("--no-edit"), row->worktree.branch},
            row->worktree.path
        );
        return;
    }
    const QString into{target->worktree.path};
    const QString merged{row->worktree.path};
    m_git.runMerging(
        urlOf(into),
        {QStringLiteral("merge"), QStringLiteral("--squash"), row->worktree.branch},
        [this, into, merged](const Git::Result &squashed) {
            if (!squashed.ok()) {
                emit Events::shared().indexChanged();
                if (stoppedOnConflicts(squashed)) {
                    emit conflictsIn(into);
                } else {
                    emit failed(messageOf(squashed));
                }
                emit finished();
                return;
            }
            // Committed with git's squash message (SQUASH_MSG), no editor.
            runIn(
                into,
                {QStringLiteral("-c"),
                 QStringLiteral("core.editor=true"),
                 QStringLiteral("commit"),
                 QStringLiteral("--no-edit")},
                merged
            );
        }
    );
}

void Worktrees::setBase(const QString &path, const QString &base)
{
    const Row *const row{rowAt(path)};
    if (row == nullptr || row->worktree.branch.isEmpty()) {
        return;
    }
    const QString key{QStringLiteral("branch.%1.kodeBase").arg(row->worktree.branch)};
    run(base.trimmed().isEmpty() ? QStringList{QStringLiteral("config"), QStringLiteral("--unset"), key}
                                 : QStringList{QStringLiteral("config"), key, base.trimmed()});
}

void Worktrees::readStatus(qint32 row)
{
    if (m_rows.at(row).worktree.missing()) {
        return;
    }
    const quint32 generation{m_generation};
    m_git.run(
        urlOf(m_rows.at(row).worktree.path),
        {QStringLiteral("status"),
         QStringLiteral("--porcelain=v2"),
         QStringLiteral("--branch"),
         QStringLiteral("-z"),
         QStringLiteral("--untracked-files=no")},
        {},
        [this, row, generation](const Git::Result &result) {
            if (generation != m_generation || row >= m_rows.size() || !result.ok()) {
                return;
            }
            m_rows[row].status = parseStatus(result.output).branch;
            emit dataChanged(index(row), index(row), {AheadRole, BehindRole, ChangedRole, HasUpstreamRole});
        }
    );
}

QUrl Worktrees::urlOf(const QString &path) const
{
    QUrl url{m_root};
    url.setPath(path);
    return url;
}

void Worktrees::open(const QString &path, bool here) const
{
    if (sdk::Workspace *const workspace{sdk::Workspace::shared()}) {
        workspace->openFolder(urlOf(path), here);
    }
}

QString Worktrees::folderFor(const QString &branch) const
{
    // Beside the main worktree, whichever the window is on.
    const auto main{std::ranges::find_if(m_rows, [](const Row &row) { return row.worktree.main(); })};
    // A remote's branch ("origin/x") makes a local "x".
    const QString name{
        m_remoteBranches.contains(branch.trimmed()) ? branch.trimmed().section(u'/', 1) : branch.trimmed()
    };
    // Options' folder: <folder>/<repository>/<branch>.
    const QString repository{main != m_rows.end() ? main->worktree.path : m_root.path()};
    const QString chosen{Options::shared().worktreesFolder().trimmed()};
    if (!chosen.isEmpty() && m_root.isLocalFile()) {
        QString branchFolder{name};
        branchFolder.replace(u'/', u'-');
        return QDir::cleanPath(chosen + u'/' + repository.section(u'/', -1) + u'/' + branchFolder);
    }
    return worktreeFolder(repository, name);
}

void Worktrees::readBranches()
{
    m_git.run(
        m_root,
        {QStringLiteral("for-each-ref"),
         QStringLiteral("--format=") + refsFormat(),
         QStringLiteral("refs/heads"),
         QStringLiteral("refs/remotes")},
        {},
        [this](const Git::Result &result) {
            const QList<BranchRef> refs{result.ok() ? refsOf(result.output) : QList<BranchRef>{}};
            QStringList locals;
            m_freeBranches.clear();
            m_remoteBranches.clear();
            for (const BranchRef &ref : refs) {
                if (!ref.remote()) {
                    locals.append(ref.name);
                    if (ref.worktree.isEmpty()) {
                        m_freeBranches.append(ref.name);
                    }
                }
            }
            for (const BranchRef &ref : refs) {
                if (ref.remote() && !ref.name.endsWith(u"/HEAD") && !locals.contains(ref.name.section(u'/', 1))) {
                    m_remoteBranches.append(ref.name);
                }
            }
            m_startPoints = QStringList{QStringLiteral("HEAD")} + locals;
            for (const BranchRef &ref : refs) {
                if (ref.remote() && !ref.name.endsWith(u"/HEAD")) {
                    m_startPoints.append(ref.name);
                }
            }
            emit branchesRead();
        }
    );
}

void Worktrees::add(bool newBranch, const QString &name, const QString &folder, const QString &start, bool open)
{
    const QString branch{name.trimmed()};
    if (branch.isEmpty()) {
        return;
    }
    const QString path{folder.trimmed().isEmpty() ? folderFor(branch) : folder.trimmed()};
    const WorktreeBranch kind{
        newBranch ? WorktreeBranch::New
                  : (m_remoteBranches.contains(branch) ? WorktreeBranch::Remote : WorktreeBranch::Local)
    };
    const QString from{start.trimmed() == u"HEAD" ? QString{} : start.trimmed()};
    if (kind != WorktreeBranch::New) {
        run(worktreeAddArguments(kind, branch, path, from), {}, open ? path : QString{});
        return;
    }
    // Its base: where it starts, else the window's branch.
    const auto here{std::ranges::find_if(m_rows, [this](const Row &row) { return urlOf(row.worktree.path) == m_root; })
    };
    const QString base{!from.isEmpty() ? from : (here != m_rows.end() ? here->worktree.branch : QString{})};
    m_git.run(
        m_root,
        worktreeAddArguments(kind, branch, path, from),
        {},
        [this, branch, base, path, open](const Git::Result &result) {
            emit Events::shared().headChanged();
            if (!result.ok()) {
                emit failed(messageOf(result));
                emit finished();
                return;
            }
            if (!base.isEmpty()) {
                m_git.run(
                    m_root,
                    {QStringLiteral("config"), QStringLiteral("branch.%1.kodeBase").arg(branch), base},
                    {},
                    [](const Git::Result &) {}
                );
            }
            if (open) {
                this->open(path, false);
            }
            emit finished();
        }
    );
}

void Worktrees::remove(const QString &path, bool force, bool withBranch)
{
    const Row *const row{rowAt(path)};
    const QString branch{withBranch && row != nullptr ? row->worktree.branch : QString{}};
    sdk::Workspace *const workspace{sdk::Workspace::shared()};
    if (workspace == nullptr) {
        removeNow(path, force, branch);
        return;
    }
    m_removing = path;
    m_removingBranch = branch;
    m_forceRemove = force;
    workspace->closeFolder(urlOf(path));
}

void Worktrees::folderClosed(const QUrl &folder, bool closed)
{
    if (m_removing.isEmpty() || withoutSlash(folder.path()) != withoutSlash(m_removing)) {
        return;
    }
    const QString path{std::exchange(m_removing, {})};
    const QString branch{std::exchange(m_removingBranch, {})};
    if (closed) {
        removeNow(path, m_forceRemove, branch);
    }
}

void Worktrees::removeNow(const QString &path, bool force, const QString &branch)
{
    QStringList arguments{QStringLiteral("worktree"), QStringLiteral("remove")};
    if (force) {
        arguments.append(QStringLiteral("--force"));
    }
    arguments.append(path);
    if (branch.isEmpty()) {
        run(arguments, force ? QString{} : path);
        return;
    }
    m_git.run(m_root, arguments, {}, [this, path, force, branch](const Git::Result &result) {
        if (result.ok()) {
            run({QStringLiteral("branch"), QStringLiteral("-d"), branch});
            return;
        }
        emit Events::shared().headChanged();
        const QString message{messageOf(result)};
        if (!force && message.contains(u"--force")) {
            emit dirty(path);
        } else {
            emit failed(message);
        }
        emit finished();
    });
}

void Worktrees::sync(const QString &path)
{
    runRemote(path, Remotes::Action::Sync);
}

void Worktrees::pull(const QString &path)
{
    runRemote(path, Remotes::Action::Pull);
}

void Worktrees::push(const QString &path)
{
    runRemote(path, Remotes::Action::Push);
}

void Worktrees::runRemote(const QString &path, Remotes::Action action)
{
    const auto found{std::ranges::find_if(m_rows, [&path](const Row &row) { return row.worktree.path == path; })};
    if (found == m_rows.end() || found->worktree.missing()) {
        return;
    }
    Remotes::shared().run(this, urlOf(path), found->status, action);
}

void Worktrees::syncAll()
{
    if (!m_syncing.isEmpty() || !m_syncQueue.isEmpty()) {
        return;
    }
    m_synced.clear();
    m_syncSkipped.clear();
    m_syncFailed.clear();
    for (const Row &row : std::as_const(m_rows)) {
        const QString name{row.worktree.path.section(u'/', -1)};
        if (row.worktree.missing()) {
            continue;
        }
        if (!row.status.hasUpstream() || row.status.detached()) {
            m_syncSkipped.append(tr("%1 (no upstream)").arg(name));
        } else if (row.status.hasChanges()) {
            m_syncSkipped.append(tr("%1 (changes)").arg(name));
        } else {
            m_syncQueue.append(row.worktree.path);
        }
    }
    syncNext();
}

void Worktrees::syncNext()
{
    while (!m_syncQueue.isEmpty()) {
        const QString path{m_syncQueue.takeFirst()};
        const auto found{std::ranges::find_if(m_rows, [&path](const Row &row) { return row.worktree.path == path; })};
        if (found == m_rows.end() || !Remotes::shared().activity(urlOf(path)).isEmpty()) {
            m_syncSkipped.append(tr("%1 (busy)").arg(path.section(u'/', -1)));
            continue;
        }
        m_syncing = path;
        Remotes::shared().run(this, urlOf(path), found->status, Remotes::Action::Sync);
        return;
    }
    QStringList parts;
    if (!m_synced.isEmpty()) {
        parts.append(tr("Synced: %1.").arg(m_synced.join(QStringLiteral(", "))));
    }
    if (!m_syncSkipped.isEmpty()) {
        parts.append(tr("Skipped: %1.").arg(m_syncSkipped.join(QStringLiteral(", "))));
    }
    if (!m_syncFailed.isEmpty()) {
        parts.append(tr("Failed: %1").arg(m_syncFailed.join(QStringLiteral("\n"))));
    }
    emit syncedAll(parts.join(QStringLiteral("\n")));
}

void Worktrees::compareActive(const QString &path)
{
    const sdk::Workspace *const workspace{sdk::Workspace::shared()};
    const sdk::DocumentRef *const document{workspace != nullptr ? workspace->activeDocument() : nullptr};
    if (document == nullptr) {
        emit failed(tr("No document is open in this window."));
        return;
    }
    const QUrl file{document->url()};
    const QString root{withoutSlash(m_root.path())};
    if (file.scheme() != m_root.scheme() || file.host() != m_root.host() || !file.path().startsWith(root + u'/')) {
        emit failed(tr("The document is not in this worktree."));
        return;
    }
    const QString relative{file.path().sliced(root.size())};
    const QString name{path.section(u'/', -1)};
    sdk::Files::read(urlOf(path + relative), this, [file, name](std::expected<QByteArray, QString> bytes) {
        sdk::Workspace *const shown{sdk::Workspace::shared()};
        const sdk::DocumentRef *const now{shown != nullptr ? shown->document(file) : nullptr};
        if (now == nullptr) {
            return;
        }
        shown->compare(
            file,
            bytes ? QString::fromUtf8(*bytes) : QString{},
            now->text(),
            {bytes ? name : tr("%1 (missing)").arg(name), tr("This Worktree")}
        );
    });
}

void Worktrees::activityChanged(const QUrl &root)
{
    // Sync All: once one ends (its failure, told right after, recorded first) the next.
    if (!m_syncing.isEmpty() && urlOf(m_syncing) == root && Remotes::shared().activity(root).isEmpty()) {
        QTimer::singleShot(0, this, [this] {
            const QString name{std::exchange(m_syncing, {}).section(u'/', -1)};
            if (!std::ranges::any_of(m_syncFailed, [&name](const QString &failure) {
                    return failure.startsWith(name + u':');
                })) {
                m_synced.append(name);
            }
            syncNext();
        });
    }
    for (qint32 row{0}; row < m_rows.size(); ++row) {
        if (urlOf(m_rows.at(row).worktree.path) == root) {
            emit dataChanged(index(row), index(row), {BusyRole});
        }
    }
}

void Worktrees::switchBranch(const QString &path, const QString &branch)
{
    if (branch.startsWith(u'-')) {
        return;
    }
    m_git.run(urlOf(path), {QStringLiteral("switch"), branch}, {}, [this](const Git::Result &result) {
        emit Events::shared().headChanged();
        if (!result.ok()) {
            emit failed(messageOf(result));
        }
        emit finished();
    });
}

void Worktrees::move(const QString &path, const QString &folder)
{
    const QString target{withoutSlash(folder.trimmed())};
    if (target.isEmpty() || target == withoutSlash(path)) {
        return;
    }
    m_git.run(
        m_root,
        {QStringLiteral("worktree"), QStringLiteral("move"), path, target},
        {},
        [this, path, target](const Git::Result &result) {
            emit Events::shared().headChanged();
            if (!result.ok()) {
                emit failed(messageOf(result));
            } else if (sdk::Workspace *const workspace{sdk::Workspace::shared()}) {
                workspace->followMove(urlOf(path), urlOf(target));
            }
            emit finished();
        }
    );
}

void Worktrees::lock(const QString &path, const QString &reason)
{
    QStringList arguments{QStringLiteral("worktree"), QStringLiteral("lock")};
    if (!reason.trimmed().isEmpty()) {
        arguments.append({QStringLiteral("--reason"), reason.trimmed()});
    }
    arguments.append(path);
    run(arguments);
}

void Worktrees::unlock(const QString &path)
{
    run({QStringLiteral("worktree"), QStringLiteral("unlock"), path});
}

void Worktrees::prune()
{
    run({QStringLiteral("worktree"), QStringLiteral("prune")});
}

void Worktrees::repair()
{
    run({QStringLiteral("worktree"), QStringLiteral("repair")});
}

void Worktrees::reveal(const QString &path) const
{
    if (local()) {
        QProcess::startDetached(QStringLiteral("/usr/bin/open"), {QStringLiteral("-R"), path});
    }
}

void Worktrees::openTerminal(const QString &path) const
{
    if (!local()) {
        return;
    }
    // Konsoll (the rask-project's terminal) when it is there, else Apple's.
    QProcess::startDetached(
        QStringLiteral("/bin/sh"),
        {QStringLiteral("-c"),
         QStringLiteral("open -a Konsoll \"$1\" 2>/dev/null || open -a Terminal \"$1\""),
         QStringLiteral("sh"),
         path}
    );
}

QString Worktrees::branchOf(const QString &path) const
{
    const Row *const row{rowAt(path)};
    return row != nullptr ? row->worktree.branch : QString{};
}

void Worktrees::copyPath(const QString &path) const
{
    QGuiApplication::clipboard()->setText(path);
}

void Worktrees::run(const QStringList &arguments, const QString &dirtyPath, const QString &opened)
{
    if (m_root.isEmpty()) {
        return;
    }
    m_git.run(m_root, arguments, {}, [this, dirtyPath, opened](const Git::Result &result) {
        emit Events::shared().headChanged();
        const QString message{result.ok() ? QString{} : messageOf(result)};
        if (result.ok() && !opened.isEmpty()) {
            open(opened, false);
        } else if (!dirtyPath.isEmpty() && message.contains(u"--force")) {
            emit dirty(dirtyPath);
        } else if (!result.ok()) {
            emit failed(message);
        }
        emit finished();
    });
}

} // namespace kode::plugins::git
