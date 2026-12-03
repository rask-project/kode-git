#include "Stashes.h"

#include "Blame.h"
#include "Events.h"

#include <Kode/Sdk/Workspace.h>

#include <QDateTime>
#include <QGuiApplication>

#include <algorithm>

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

Stashes::Stashes(QObject *parent) : QAbstractListModel{parent}
{
    m_refresh.setSingleShot(true);
    m_refresh.setInterval(100);
    connect(&m_refresh, &QTimer::timeout, this, &Stashes::read);
    connect(&Events::shared(), &Events::indexChanged, &m_refresh, qOverload<>(&QTimer::start));
    connect(&Events::shared(), &Events::headChanged, &m_refresh, qOverload<>(&QTimer::start));
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive) {
            m_refresh.start();
        }
    });
}

void Stashes::setRoot(const QUrl &root)
{
    if (root == m_root) {
        return;
    }
    m_root = root;
    beginResetModel();
    m_entries.clear();
    endResetModel();
    emit rootChanged();
    emit changed();
    read();
}

qint32 Stashes::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<qint32>(m_entries.size());
}

QVariant Stashes::data(const QModelIndex &index, qint32 role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const StashEntry &entry{m_entries.at(index.row())};
    switch (role) {
    case RefRole:
        return entry.ref;
    case MessageRole:
        return entry.message;
    case BranchRole:
        return entry.branch;
    case AgoRole:
        return relativeTime(entry.time, QDateTime::currentSecsSinceEpoch());
    default:
        return {};
    }
}

QHash<qint32, QByteArray> Stashes::roleNames() const
{
    return {{RefRole, "ref"}, {MessageRole, "message"}, {BranchRole, "branch"}, {AgoRole, "ago"}};
}

void Stashes::read()
{
    if (m_root.isEmpty()) {
        return;
    }
    if (m_reading != 0U) {
        m_reading = 2U;
        return;
    }
    m_reading = 1U;
    const QUrl root{m_root};
    m_git.run(root, stashListArguments(), {}, [this, root](const Git::Result &result) {
        const bool again{m_reading == 2U || root != m_root};
        m_reading = 0U;
        if (root == m_root) {
            QList<StashEntry> entries{result.ok() ? stashesOf(result.output) : QList<StashEntry>{}};
            const bool same{std::ranges::equal(entries, m_entries, [](const StashEntry &a, const StashEntry &b) {
                return a.hash == b.hash && a.ref == b.ref;
            })};
            if (!same) {
                beginResetModel();
                m_entries = std::move(entries);
                endResetModel();
                emit changed();
            }
        }
        if (again) {
            read();
        }
    });
}

void Stashes::stash(const QString &message, bool untracked)
{
    QStringList arguments{QStringLiteral("stash"), QStringLiteral("push")};
    if (untracked) {
        arguments.append(QStringLiteral("--include-untracked"));
    }
    if (!message.trimmed().isEmpty()) {
        arguments.append({QStringLiteral("-m"), message.trimmed()});
    }
    run(arguments);
}

void Stashes::apply(const QString &ref)
{
    run({QStringLiteral("stash"), QStringLiteral("apply"), ref});
}

void Stashes::pop(const QString &ref)
{
    run({QStringLiteral("stash"), QStringLiteral("pop"), ref});
}

void Stashes::drop(const QString &ref)
{
    run({QStringLiteral("stash"), QStringLiteral("drop"), ref});
}

void Stashes::show(const QString &ref)
{
    const auto entry{std::ranges::find(m_entries, ref, &StashEntry::ref)};
    if (entry == m_entries.end()) {
        return;
    }
    const QString hash{entry->hash};
    const QString message{entry->message};
    QUrl file{m_root};
    // Named for the highlighting (a patch) and by its commit: refs move as stashes come and go.
    file.setPath(m_root.path() + QStringLiteral("/stash-%1.diff").arg(hash.left(7)));
    m_git.run(
        m_root,
        {QStringLiteral("stash"),
         QStringLiteral("show"),
         QStringLiteral("-p"),
         QStringLiteral("--include-untracked"),
         hash},
        {},
        [this, file, message](const Git::Result &result) {
            if (!result.ok()) {
                emit failed(messageOf(result));
                return;
            }
            if (sdk::Workspace *const workspace{sdk::Workspace::shared()}) {
                workspace->openText(file, QString::fromUtf8(result.output), message);
            }
        }
    );
}

void Stashes::run(const QStringList &arguments)
{
    if (busy() || m_root.isEmpty()) {
        return;
    }
    m_busy = 1U;
    emit busyChanged();
    m_git.run(m_root, arguments, {}, [this](const Git::Result &result) {
        m_busy = 0U;
        emit busyChanged();
        if (!result.ok()) {
            emit failed(messageOf(result));
        }
        // A drop moves only refs/stash, which no one watches.
        read();
        emit Events::shared().indexChanged();
    });
}

} // namespace kode::plugins::git
