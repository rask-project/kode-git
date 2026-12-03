#pragma once

#include "Git.h"
#include "Stash.h"

#include <QAbstractListModel>
#include <QTimer>
#include <QUrl>
#include <QtQmlIntegration/qqmlintegration.h>

namespace kode::plugins::git
{

// The Git page's Stashes section (docs/GIT.md, "Stash"): the repository's
// stashes, newest first, read again after the repository changes; making
// one (a message, untracked files or not), applying, popping, dropping and
// showing one's diff.
class Stashes : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QUrl root READ root WRITE setRoot NOTIFY rootChanged)
    Q_PROPERTY(qint64 count READ count NOTIFY changed)
    // A stash made, applied… under way.
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
public:
    enum Role : quint16 {
        RefRole = Qt::UserRole + 1,
        MessageRole,
        BranchRole,
        AgoRole,
    };

    explicit Stashes(QObject *parent = nullptr);

    [[nodiscard]] QUrl root() const { return m_root; }
    void setRoot(const QUrl &root);
    [[nodiscard]] qint64 count() const noexcept { return m_entries.size(); }
    [[nodiscard]] bool busy() const noexcept { return m_busy != 0U; }

    [[nodiscard]] qint32 rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, qint32 role) const override;
    [[nodiscard]] QHash<qint32, QByteArray> roleNames() const override;

    // The work tree's changes stashed (`untracked`: new files too).
    Q_INVOKABLE void stash(const QString &message, bool untracked);
    // By ref ("stash@{1}"); pop and apply may stop on conflicts (failed()).
    Q_INVOKABLE void apply(const QString &ref);
    Q_INVOKABLE void pop(const QString &ref);
    Q_INVOKABLE void drop(const QString &ref);
    // Its changes as a patch, read-only in a split.
    Q_INVOKABLE void show(const QString &ref);

signals:
    void rootChanged();
    void changed();
    void busyChanged();
    void failed(const QString &message);

private:
    void read();
    void run(const QStringList &arguments);

    Git m_git;
    QTimer m_refresh;
    QUrl m_root;
    QList<StashEntry> m_entries;
    quint8 m_busy{0U};
    // A read under way, and another asked meanwhile.
    quint8 m_reading{0U};
};

} // namespace kode::plugins::git
