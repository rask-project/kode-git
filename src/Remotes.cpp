#include "Remotes.h"

#include "Options.h"

#include "Events.h"

#include <QCoreApplication>

#include <memory>

namespace kode::plugins::git
{

namespace
{

[[nodiscard]] QString fullMessageOf(const Git::Result &result)
{
    const QString output{QString::fromUtf8(result.output).trimmed()};
    if (result.error.isEmpty()) {
        return output;
    }
    return output.isEmpty() ? result.error.trimmed() : output + u'\n' + result.error.trimmed();
}

} // namespace

Remotes::Remotes(QObject *parent) : QObject{parent}
{
    m_notification.setBusy(true);
    m_notification.setActive(false);
}

namespace
{

// Fast-forward only, else rebasing (the plugin's setting).
QStringList pullArguments()
{
    return {
        QStringLiteral("pull"),
        Options::shared().pullRebase() ? QStringLiteral("--rebase") : QStringLiteral("--ff-only")
    };
}

} // namespace

Remotes &Remotes::shared()
{
    // The application's child: gone with it.
    static Remotes *const instance{std::make_unique<Remotes>(QCoreApplication::instance()).release()};
    return *instance;
}

void Remotes::run(const QObject *requester, const QUrl &root, const Branch &branch, Action action)
{
    if (root.isEmpty() || m_activity.contains(root)) {
        return;
    }
    switch (action) {
    case Action::Fetch:
        start(requester, root, {QStringLiteral("fetch"), QStringLiteral("--prune")}, tr("Fetching…"));
        return;
    case Action::Pull:
        start(requester, root, pullArguments(), tr("Pulling…"));
        return;
    case Action::Push:
        push(requester, root, branch);
        return;
    case Action::Sync:
        if (!branch.hasUpstream()) {
            push(requester, root, branch);
            return;
        }
        m_pushAfter.insert(root, branch);
        start(requester, root, pullArguments(), tr("Syncing…"));
        return;
    }
}

void Remotes::runBranch(
    const QObject *requester,
    const QUrl &root,
    const QString &branch,
    const QString &upstream,
    Action action
)
{
    if (root.isEmpty() || m_activity.contains(root)) {
        return;
    }
    const QString remote{upstream.section(u'/', 0, 0)};
    const QString remoteBranch{upstream.section(u'/', 1)};
    if (action == Action::Pull && !upstream.isEmpty()) {
        // No '+': refused unless it fast-forwards.
        start(requester, root, {QStringLiteral("fetch"), remote, remoteBranch + u':' + branch}, tr("Pulling…"));
        return;
    }
    if (action == Action::Push && !upstream.isEmpty()) {
        start(requester, root, {QStringLiteral("push"), remote, branch + u':' + remoteBranch}, tr("Pushing…"));
        return;
    }
    if (action == Action::Push) {
        push(requester, root, {.name = branch, .ahead = 0, .behind = 0, .flags = 0U});
    }
}

void Remotes::push(const QObject *requester, const QUrl &root, const Branch &branch)
{
    if (branch.hasUpstream() || branch.detached()) {
        start(requester, root, {QStringLiteral("push")}, tr("Pushing…"));
        return;
    }
    // Published to the first remote.
    m_activity.insert(root, tr("Publishing…"));
    emit activityChanged(root);
    const QString name{branch.name};
    m_git.run(root, {QStringLiteral("remote")}, {}, [this, requester, root, name](const Git::Result &result) {
        m_activity.remove(root);
        const QString remote{QString::fromUtf8(result.output).section(u'\n', 0, 0).trimmed()};
        if (remote.isEmpty()) {
            emit activityChanged(root);
            emit failed(requester, tr("The repository has no remote to push to."));
            return;
        }
        start(
            requester,
            root,
            {QStringLiteral("push"), QStringLiteral("--set-upstream"), remote, name},
            tr("Publishing…")
        );
    });
}

void Remotes::start(const QObject *requester, const QUrl &root, const QStringList &arguments, const QString &activity)
{
    m_activity.insert(root, activity);
    emit activityChanged(root);
    updateNotification();
    // A pull that rebases may stop on conflicts: resolved in place (the operation's bar), not a failure.
    m_git.runMerging(root, arguments, [this, requester, root](const Git::Result &result) {
        if (!result.ok()) {
            m_pushAfter.remove(root);
            finish(root);
            if (!stoppedOnConflicts(result)) {
                emit failed(requester, fullMessageOf(result));
            }
            return;
        }
        if (m_pushAfter.contains(root)) {
            m_activity.remove(root);
            const Branch branch{m_pushAfter.take(root)};
            // A pull moved HEAD: read again before the push.
            emit Events::shared().headChanged();
            push(requester, root, branch);
            return;
        }
        finish(root);
    });
}

void Remotes::finish(const QUrl &root)
{
    m_activity.remove(root);
    emit activityChanged(root);
    updateNotification();
    // A pull moves HEAD; fetch and push the remote's branches: everything read again.
    emit Events::shared().headChanged();
}

void Remotes::updateNotification()
{
    m_notification.setText(m_activity.isEmpty() ? QString{} : QStringLiteral("git: ") + m_activity.cbegin().value());
    m_notification.setActive(!m_activity.isEmpty());
}

} // namespace kode::plugins::git
