#pragma once

#include "Blame.h"
#include "Git.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QUrl>
#include <QVariantMap>
#include <QtQmlIntegration/qqmlintegration.h>

#include <vector>

namespace kode::sdk
{
class DocumentRef;
} // namespace kode::sdk

namespace kode::plugins::git
{

// Who changed each line of the open documents in a repository, as GitLens
// tells it (docs/GIT.md, section 3): `git blame --porcelain --contents -`
// over the document's text, so unsaved lines read "Uncommitted"; asked as
// a document comes into view (once), after it is saved and when Kode comes
// back to the front (HEAD may have moved); shown as the document's labels:
// after the caret's line and, toggled, in the gutter's column.
class Blamer : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    // The caret's line's annotation (the column stays its own).
    Q_PROPERTY(bool lineBlame READ lineBlame WRITE setLineBlame NOTIFY optionsChanged)
    // Whitespace changes are not changes (-w).
    Q_PROPERTY(bool ignoreWhitespace READ ignoreWhitespace WRITE setIgnoreWhitespace NOTIFY optionsChanged)
    // The Component shown over a label (made with `line` and `key`, the commit's hash).
    Q_PROPERTY(QObject *tip READ tip WRITE setTip NOTIFY optionsChanged)
public:
    explicit Blamer(QObject *parent = nullptr);

    [[nodiscard]] bool lineBlame() const noexcept { return (m_flags & LineBlame) != 0U; }
    void setLineBlame(bool shown);
    [[nodiscard]] bool ignoreWhitespace() const noexcept { return (m_flags & IgnoreWhitespace) != 0U; }
    void setIgnoreWhitespace(bool ignore);
    [[nodiscard]] QObject *tip() const { return m_tip; }
    void setTip(QObject *tip);

    // The active document's column of labels, shown or hidden.
    Q_INVOKABLE void toggleFileBlame();
    // A commit of the active document's blame, for its tip:
    // {hash, author, email, time (ms), summary, uncommitted}; empty: unknown.
    Q_INVOKABLE [[nodiscard]] QVariantMap commit(const QString &hash) const;
    // Its whole message and its page on the remote's site: detailsFound().
    Q_INVOKABLE void requestDetails(const QString &hash);
    // Line History of the active document's `line` (0-based).
    Q_INVOKABLE void lineHistory(qint32 line) const;

signals:
    void optionsChanged();
    void detailsFound(const QString &hash, const QString &message, const QString &link);

private:
    static constexpr quint32 LineBlame{1U};
    static constexpr quint32 IgnoreWhitespace{2U};

    // What a folder's repository tells once: the user's email, its blame-ignore file.
    struct Repository {
        static constexpr quint64 Known{1U};
        static constexpr quint64 NotGit{2U};
        QString email;
        QString ignoreRevs;
        QString remote;
        quint64 flags{0U};
    };
    struct Entry {
        QPointer<sdk::DocumentRef> document;
        Blame blame;
        static constexpr quint64 Done{1U};
        static constexpr quint64 Running{2U};
        quint64 flags{0U};
    };

    void blame(sdk::DocumentRef *document);
    void run(Entry &entry);
    void finished(const sdk::DocumentRef *document, qint64 version, const Git::Result &result);
    void show(const Entry &entry) const;
    // Then `done`, once the folder's repository is known.
    void knowRepository(const QUrl &folder, std::function<void()> done);
    [[nodiscard]] Entry &entryOf(sdk::DocumentRef *document);
    [[nodiscard]] const Entry *activeEntry() const;

    Git m_git;
    std::vector<Entry> m_entries;
    QHash<QUrl, Repository> m_repositories;
    // Waiting for a repository to be known.
    QHash<QUrl, std::vector<std::function<void()>>> m_waiting;
    QPointer<QObject> m_tip;
    quint32 m_flags{LineBlame | IgnoreWhitespace};
};

} // namespace kode::plugins::git
