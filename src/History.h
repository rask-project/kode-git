#pragma once

#include "Git.h"
#include "Log.h"

#include <QAbstractListModel>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QtQmlIntegration/qqmlintegration.h>

namespace kode::plugins::git
{

// The Git page's History section (docs/GIT.md, "History"): the
// repository's commits, the file in view's (followed through renames) or
// some of its lines' (`log -L`), a page at a time while `active`, filtered
// by message, "@author" or "/path" (the repository's); one commit opened at
// a time (its message and files); a commit's actions.
class History : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QUrl root READ root WRITE setRoot NOTIFY rootChanged)
    // Read only while shown.
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY changed)
    Q_PROPERTY(Scope scope READ scope WRITE setScope NOTIFY changed)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY changed)
    // The file shown (relative to the root); empty: none.
    Q_PROPERTY(QString path READ path NOTIFY changed)
    Q_PROPERTY(qint32 firstLine READ firstLine NOTIFY changed)
    Q_PROPERTY(qint32 lastLine READ lastLine NOTIFY changed)
    Q_PROPERTY(qint32 count READ count NOTIFY changed)
    Q_PROPERTY(bool hasMore READ hasMore NOTIFY changed)
    Q_PROPERTY(bool loading READ loading NOTIFY changed)
    // The commit opened, its whole message and files ({path, oldPath, status}).
    Q_PROPERTY(QString openHash READ openHash NOTIFY openChanged)
    Q_PROPERTY(QString message READ message NOTIFY openChanged)
    Q_PROPERTY(QVariantList files READ files NOTIFY openChanged)

public:
    enum class Scope : quint8 {
        Repository,
        File,
        Lines,
    };
    Q_ENUM(Scope)

    enum Role : quint16 {
        HashRole = Qt::UserRole + 1,
        ShortHashRole,
        AuthorRole,
        EmailRole,
        DateRole,
        AgoRole,
        RefsRole,
        SummaryRole,
        OpenRole,
    };

    explicit History(QObject *parent = nullptr);

    [[nodiscard]] QUrl root() const { return m_root; }
    void setRoot(const QUrl &root);
    [[nodiscard]] bool active() const noexcept { return m_active != 0U; }
    void setActive(bool active);
    [[nodiscard]] Scope scope() const noexcept { return m_scope; }
    void setScope(Scope scope);
    [[nodiscard]] QString filter() const { return m_filter; }
    void setFilter(const QString &filter);
    [[nodiscard]] QString path() const { return m_path; }
    [[nodiscard]] qint32 firstLine() const noexcept { return m_firstLine; }
    [[nodiscard]] qint32 lastLine() const noexcept { return m_lastLine; }
    [[nodiscard]] qint32 count() const noexcept { return static_cast<qint32>(m_commits.size()); }
    [[nodiscard]] bool hasMore() const noexcept { return m_hasMore != 0U; }
    [[nodiscard]] bool loading() const noexcept { return m_loading != 0U; }
    [[nodiscard]] QString openHash() const { return m_openHash; }
    [[nodiscard]] QString message() const { return m_message; }
    [[nodiscard]] QVariantList files() const;

    [[nodiscard]] qint32 rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, qint32 role) const override;
    [[nodiscard]] QHash<qint32, QByteArray> roleNames() const override;

    // `file`'s lines first…last (1-based): Line History.
    Q_INVOKABLE void showLines(const QUrl &file, qint32 first, qint32 last);
    Q_INVOKABLE void loadMore();
    // Opens the commit (closing the one open), or closes it.
    Q_INVOKABLE void toggle(const QString &hash);
    // A file of the open commit against its first parent, in a split.
    Q_INVOKABLE void compareFile(const QString &path, const QString &oldPath, const QString &status);
    // The file shown as it was at `hash`, read-only.
    Q_INVOKABLE void openAtRevision(const QString &hash);
    // The file shown at `hash` against its document (or the file on disk).
    Q_INVOKABLE void compareWithCurrent(const QString &hash);
    Q_INVOKABLE void copyHash(const QString &hash) const;
    // Its page on GitHub, GitLab or Bitbucket (the origin remote's); empty: none.
    Q_INVOKABLE [[nodiscard]] QString webLink(const QString &hash) const;
    Q_INVOKABLE void revertCommit(const QString &hash);
    Q_INVOKABLE void cherryPick(const QString &hash);
    // HEAD detached at `hash`.
    Q_INVOKABLE void checkout(const QString &hash);

signals:
    void rootChanged();
    void changed();
    void openChanged();
    void failed(const QString &message);
    // showLines(): the section opens on them.
    void linesShown();

private:
    void followDocument();
    void takeLines();
    // From the first commit again, as many as were loaded.
    void read();
    void readPage(qint64 skip, qint32 count);
    void readOpen();
    [[nodiscard]] QUrl urlOf(const QString &path) const;
    [[nodiscard]] const CommitRef *commit(const QString &hash) const;
    void run(const QStringList &arguments);

    Git m_git;
    QTimer m_refresh;
    QUrl m_root;
    QString m_filter;
    QString m_path;
    QString m_openHash;
    // The origin remote's URL, read with the root.
    QString m_remote;
    QString m_message;
    QList<CommitRef> m_commits;
    QList<ChangedFile> m_files;
    // Drops a page read for an older query.
    quint64 m_generation{0};
    qint32 m_firstLine{0};
    qint32 m_lastLine{0};
    Scope m_scope{Scope::Repository};
    quint8 m_active{0U};
    quint8 m_hasMore{0U};
    quint8 m_loading{0U};
};

} // namespace kode::plugins::git
