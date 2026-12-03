#pragma once

#include "Git.h"
#include "Refs.h"

#include <QAbstractListModel>
#include <QTimer>
#include <QUrl>
#include <QtQmlIntegration/qqmlintegration.h>

namespace kode::plugins::git
{

// The Git page's Branches section (docs/GIT.md, "The Git page"): a
// repository's local branches, the current one first, then a title row
// for its remotes' (`isTitle`) and theirs while shown (`git for-each-ref`, read again after the repository
// changes); switching, creating, renaming and deleting them.
class Branches : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    // The repository's root (Repository's).
    Q_PROPERTY(QUrl root READ root WRITE setRoot NOTIFY rootChanged)
    Q_PROPERTY(bool remotesShown READ remotesShown WRITE setRemotesShown NOTIFY changed)
    Q_PROPERTY(qint64 localCount READ localCount NOTIFY changed)
    Q_PROPERTY(qint64 remoteCount READ remoteCount NOTIFY changed)
    // The local branches' names, the current one first (the status bar's menu).
    Q_PROPERTY(QStringList localNames READ localNames NOTIFY changed)
    // Read at least once since the root was set.
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
public:
    enum Role : quint16 {
        NameRole = Qt::UserRole + 1,
        UpstreamRole,
        WorktreeRole,
        AheadRole,
        BehindRole,
        CurrentRole,
        RemoteRole,
        GoneRole,
        IsTitleRole,
    };

    explicit Branches(QObject *parent = nullptr);

    [[nodiscard]] QUrl root() const { return m_root; }
    void setRoot(const QUrl &root);
    [[nodiscard]] bool remotesShown() const noexcept { return m_remotesShown != 0U; }
    void setRemotesShown(bool shown);
    [[nodiscard]] qint64 localCount() const noexcept { return m_localCount; }
    [[nodiscard]] qint64 remoteCount() const noexcept { return m_branches.size() - m_localCount; }
    [[nodiscard]] QStringList localNames() const;
    [[nodiscard]] bool ready() const noexcept { return m_ready != 0U; }

    [[nodiscard]] qint32 rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, qint32 role) const override;
    [[nodiscard]] QHash<qint32, QByteArray> roleNames() const override;

    // A local branch checked out; a remote's as a local one tracking it.
    Q_INVOKABLE void switchTo(const QString &name);
    // `name` from `from` (empty: HEAD), checked out.
    Q_INVOKABLE void create(const QString &name, const QString &from);
    Q_INVOKABLE void rename(const QString &name, const QString &newName);
    // `upstream` ("origin/main") as `name`'s; empty: none.
    Q_INVOKABLE void setUpstream(const QString &name, const QString &upstream);
    // Not merged and not `force`d: notMerged(name) instead.
    Q_INVOKABLE void remove(const QString &name, bool force);

signals:
    void rootChanged();
    void changed();
    void failed(const QString &message);
    void notMerged(const QString &name);

private:
    void read();
    // The branch at a row (the title's: none).
    [[nodiscard]] const BranchRef *branchAt(qint32 row) const;
    // Failures told (`unmerged`: the branch a refused delete is of, notMerged()).
    void run(const QStringList &arguments, const QString &unmerged = {});

    Git m_git;
    QTimer m_refresh;
    QUrl m_root;
    QList<BranchRef> m_branches;
    qint64 m_localCount{0};
    quint32 m_remotesShown{0U};
    quint32 m_reading{0U};
    quint32 m_ready{0U};
};

} // namespace kode::plugins::git
