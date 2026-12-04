#pragma once

#include "Git.h"
#include "Status.h"

#include <Kode/Sdk/Notification.h>

#include <QHash>
#include <QObject>
#include <QUrl>

namespace kode::plugins::git
{

// Fetch, pull, push and sync, one at a time per repository, for the Git
// page and the status bar's branch alike: what runs in Kode's notification
// (a spinner and the command), the repositories read again after it.
class Remotes : public QObject
{
    Q_OBJECT
public:
    enum class Action : quint8 {
        Fetch,
        // Fast-forward only.
        Pull,
        // Without an upstream: published to the first remote (-u).
        Push,
        // Pull, then push.
        Sync,
    };

    explicit Remotes(QObject *parent = nullptr);

    [[nodiscard]] static Remotes &shared();

    // `action` on the repository at `root` on its branch `branch`; a failure
    // told to `requester` (failed()).
    void run(const QObject *requester, const QUrl &root, const Branch &branch, Action action);
    // As run(), for `branch`, not the one checked out (Pull: fetched into it,
    // fast-forward only; Push: to `upstream`, "origin/x"; published without one).
    void runBranch(
        const QObject *requester,
        const QUrl &root,
        const QString &branch,
        const QString &upstream,
        Action action
    );
    // What runs on `root` ("Pushing…"); empty: nothing.
    [[nodiscard]] QString activity(const QUrl &root) const { return m_activity.value(root); }

signals:
    void activityChanged(const QUrl &root);
    void failed(const QObject *requester, const QString &message);

private:
    void start(const QObject *requester, const QUrl &root, const QStringList &arguments, const QString &activity);
    void push(const QObject *requester, const QUrl &root, const Branch &branch);
    void finish(const QUrl &root);
    void updateNotification();

    Git m_git;
    sdk::Notification m_notification;
    QHash<QUrl, QString> m_activity;
    // Sync's push, waiting for its pull.
    QHash<QUrl, Branch> m_pushAfter;
};

} // namespace kode::plugins::git
