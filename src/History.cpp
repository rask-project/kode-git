#include "History.h"

#include "Blame.h"
#include "Events.h"

#include <Kode/Sdk/DocumentRef.h>
#include <Kode/Sdk/Files.h>
#include <Kode/Sdk/Workspace.h>

#include <QClipboard>
#include <QDateTime>
#include <QGuiApplication>
#include <QLocale>
#include <QPointer>

#include <algorithm>

namespace kode::plugins::git
{

namespace
{

constexpr qint32 pageSize{50};

[[nodiscard]] QString blobOf(const Git::Result &result)
{
    return result.ok() ? QString::fromUtf8(result.output) : QString{};
}

} // namespace

History::History(QObject *parent) : QAbstractListModel{parent}
{
    m_refresh.setSingleShot(true);
    m_refresh.setInterval(100);
    connect(&m_refresh, &QTimer::timeout, this, &History::read);
    connect(&Events::shared(), &Events::headChanged, this, [this] {
        if (active()) {
            m_refresh.start();
        }
    });
    if (const sdk::Workspace *const workspace{sdk::Workspace::shared()}) {
        connect(workspace, &sdk::Workspace::activeDocumentChanged, this, &History::followDocument);
    }
    connect(&Events::shared(), &Events::linesAsked, this, &History::takeLines);
}

void History::takeLines()
{
    // Its file must be under the root, known once set.
    if (m_root.isEmpty()) {
        return;
    }
    if (const std::optional<Events::Lines> lines{Events::shared().takeLines()}) {
        showLines(lines->file, lines->first, lines->last);
    }
}

void History::setRoot(const QUrl &root)
{
    if (root == m_root) {
        return;
    }
    m_root = root;
    m_remote.clear();
    emit rootChanged();
    if (!root.isEmpty()) {
        m_git.run(
            root,
            {QStringLiteral("config"), QStringLiteral("--get"), QStringLiteral("remote.origin.url")},
            {},
            [this, root](const Git::Result &result) {
                if (root == m_root && result.ok()) {
                    m_remote = QString::fromUtf8(result.output).trimmed();
                }
            }
        );
    }
    takeLines();
    followDocument();
    m_refresh.start();
}

void History::setActive(bool active)
{
    if (active == this->active()) {
        return;
    }
    m_active = active ? 1U : 0U;
    emit changed();
    if (active) {
        followDocument();
        m_refresh.start();
    }
}

void History::setScope(Scope scope)
{
    if (scope == m_scope) {
        return;
    }
    m_scope = scope;
    m_firstLine = 0;
    m_lastLine = 0;
    emit changed();
    followDocument();
    m_refresh.start();
}

void History::setFilter(const QString &filter)
{
    if (filter == m_filter) {
        return;
    }
    m_filter = filter;
    emit changed();
    m_refresh.start();
}

void History::showLines(const QUrl &file, qint32 first, qint32 last)
{
    const QString root{m_root.path()};
    if (file.scheme() != m_root.scheme() || !file.path().startsWith(root + u'/') || first < 1 || last < first) {
        return;
    }
    m_scope = Scope::Lines;
    m_path = file.path().sliced(root.size() + 1);
    m_firstLine = first;
    m_lastLine = last;
    emit changed();
    emit linesShown();
    m_refresh.start();
}

void History::followDocument()
{
    // Line History keeps its file; the repository's has none.
    if (m_scope != Scope::File) {
        if (m_scope == Scope::Repository && !m_path.isEmpty()) {
            m_path.clear();
            emit changed();
        }
        return;
    }
    const sdk::Workspace *const workspace{sdk::Workspace::shared()};
    const sdk::DocumentRef *const document{workspace != nullptr ? workspace->activeDocument() : nullptr};
    // Kode's own documents in view (a comparison, a revision) are not plugins': the last file stays.
    if (document == nullptr && !m_path.isEmpty()) {
        return;
    }
    const QUrl file{document != nullptr ? document->url() : QUrl{}};
    const QString root{m_root.path()};
    const bool inside{
        file.scheme() == m_root.scheme() && file.host() == m_root.host() && file.path().startsWith(root + u'/')
    };
    const QString path{inside ? file.path().sliced(root.size() + 1) : QString{}};
    if (path == m_path) {
        return;
    }
    m_path = path;
    emit changed();
    m_refresh.start();
}

void History::read()
{
    if (!active()) {
        return;
    }
    readPage(0, std::max(pageSize, static_cast<qint32>(m_commits.size())));
}

void History::loadMore()
{
    if (!hasMore() || loading()) {
        return;
    }
    readPage(m_commits.size(), pageSize);
}

void History::readPage(qint64 skip, qint32 count)
{
    const quint64 generation{skip == 0 ? ++m_generation : m_generation};
    const bool none{m_root.isEmpty() || (m_scope != Scope::Repository && m_path.isEmpty())};
    if (none) {
        beginResetModel();
        m_commits.clear();
        endResetModel();
        m_hasMore = 0U;
        m_loading = 0U;
        emit changed();
        return;
    }
    m_loading = 1U;
    emit changed();
    const LogQuery query{
        .path = m_path,
        .filter = m_filter,
        .skip = skip,
        .first = m_scope == Scope::Lines ? m_firstLine : 0,
        .last = m_scope == Scope::Lines ? m_lastLine : 0,
        .count = count,
    };
    m_git.run(m_root, logArguments(query), {}, [this, generation, skip, count](const Git::Result &result) {
        if (generation != m_generation) {
            return;
        }
        // A repository without commits, or a file git does not know: none.
        QList<CommitRef> commits{result.ok() ? commitsOf(result.output) : QList<CommitRef>{}};
        m_hasMore = commits.size() == count ? 1U : 0U;
        m_loading = 0U;
        if (skip == 0) {
            beginResetModel();
            m_commits = std::move(commits);
            endResetModel();
        } else if (!commits.isEmpty()) {
            const auto first{static_cast<qint32>(m_commits.size())};
            beginInsertRows({}, first, first + static_cast<qint32>(commits.size()) - 1);
            m_commits.append(std::move(commits));
            endInsertRows();
        }
        emit changed();
        // The open commit stays open while it is listed.
        if (!m_openHash.isEmpty() && commit(m_openHash) == nullptr) {
            m_openHash.clear();
            m_files.clear();
            emit openChanged();
        }
    });
}

void History::toggle(const QString &hash)
{
    const QString was{std::exchange(m_openHash, m_openHash == hash ? QString{} : hash)};
    m_message.clear();
    m_files.clear();
    emit openChanged();
    for (const QString &changed : {was, m_openHash}) {
        const auto found{std::ranges::find(m_commits, changed, &CommitRef::hash)};
        if (!changed.isEmpty() && found != m_commits.end()) {
            const QModelIndex at{index(static_cast<qint32>(found - m_commits.begin()))};
            emit dataChanged(at, at, {OpenRole});
        }
    }
    if (!m_openHash.isEmpty()) {
        readOpen();
    }
}

void History::readOpen()
{
    const CommitRef *const open{commit(m_openHash)};
    if (open == nullptr) {
        return;
    }
    const QString hash{open->hash};
    m_git.run(
        m_root,
        {QStringLiteral("show"), QStringLiteral("-s"), QStringLiteral("--format=%B"), hash},
        {},
        [this, hash](const Git::Result &result) {
            if (hash == m_openHash) {
                m_message = QString::fromUtf8(result.output).trimmed();
                emit openChanged();
            }
        }
    );
    // Against its first parent (a merge's changes as its branch brought them); the first commit's: all added.
    QStringList arguments{
        QStringLiteral("diff-tree"),
        QStringLiteral("-r"),
        QStringLiteral("-z"),
        QStringLiteral("--name-status"),
        QStringLiteral("-M")
    };
    if (open->parents.isEmpty()) {
        arguments.append({QStringLiteral("--root"), hash});
    } else {
        arguments.append({open->parents.constFirst(), hash});
    }
    m_git.run(m_root, arguments, {}, [this, hash](const Git::Result &result) {
        if (hash == m_openHash) {
            m_files = changedFilesOf(result.output);
            emit openChanged();
        }
    });
}

QVariantList History::files() const
{
    QVariantList files;
    files.reserve(m_files.size());
    for (const ChangedFile &file : m_files) {
        files.append(QVariantMap{
            {QStringLiteral("path"), file.path},
            {QStringLiteral("oldPath"), file.oldPath},
            {QStringLiteral("status"), QString{file.status}}
        });
    }
    return files;
}

void History::compareFile(const QString &path, const QString &oldPath, const QString &status)
{
    const CommitRef *const open{commit(m_openHash)};
    if (open == nullptr) {
        return;
    }
    const QString hash{open->hash};
    const QString parent{open->parents.isEmpty() ? QString{} : open->parents.constFirst()};
    const QStringList titles{
        parent.isEmpty() ? tr("None") : parent.first(std::min<qsizetype>(parent.size(), open->shortHash.size())),
        open->shortHash
    };
    const QString before{
        parent.isEmpty() || status == QLatin1String{"A"} ? QString{}
                                                         : parent + u':' + (oldPath.isEmpty() ? path : oldPath)
    };
    const QString after{status == QLatin1String{"D"} ? QString{} : hash + u':' + path};
    const QUrl file{urlOf(path)};
    const auto show{[this](const QString &object, Git::Done done) {
        if (object.isEmpty()) {
            done({.output = {}, .error = {}, .exitCode = 1});
            return;
        }
        m_git.run(m_root, {QStringLiteral("show"), object}, {}, std::move(done));
    }};
    show(before, [show, after, file, titles](const Git::Result &beforeText) {
        show(after, [beforeText = blobOf(beforeText), file, titles](const Git::Result &afterText) {
            if (sdk::Workspace *const workspace{sdk::Workspace::shared()}) {
                workspace->compare(file, beforeText, blobOf(afterText), titles);
            }
        });
    });
}

void History::openAtRevision(const QString &hash)
{
    const CommitRef *const found{commit(hash)};
    if (found == nullptr || m_path.isEmpty()) {
        return;
    }
    const QString title{found->shortHash};
    const QUrl file{urlOf(m_path)};
    m_git.run(
        m_root,
        {QStringLiteral("show"), hash + u':' + m_path},
        {},
        [this, file, title](const Git::Result &result) {
            if (!result.ok()) {
                emit failed(messageOf(result));
                return;
            }
            if (sdk::Workspace *const workspace{sdk::Workspace::shared()}) {
                workspace->openText(file, QString::fromUtf8(result.output), title);
            }
        }
    );
}

void History::compareWithCurrent(const QString &hash)
{
    const CommitRef *const found{commit(hash)};
    if (found == nullptr || m_path.isEmpty()) {
        return;
    }
    const QStringList titles{found->shortHash, tr("Working Tree")};
    const QUrl file{urlOf(m_path)};
    m_git.run(
        m_root,
        {QStringLiteral("show"), hash + u':' + m_path},
        {},
        [this, file, titles](const Git::Result &result) {
            if (!result.ok()) {
                emit failed(messageOf(result));
                return;
            }
            const QString before{QString::fromUtf8(result.output)};
            sdk::Workspace *const workspace{sdk::Workspace::shared()};
            if (workspace == nullptr) {
                return;
            }
            // Its document's text when open (unsaved changes included), else the file's.
            if (const sdk::DocumentRef *const document{workspace->document(file)}) {
                workspace->compare(file, before, document->text(), titles);
                return;
            }
            const QPointer<sdk::Workspace> shown{workspace};
            sdk::Files::read(file, this, [shown, file, before, titles](const std::expected<QByteArray, QString> &read) {
                if (shown != nullptr) {
                    shown->compare(file, before, read ? QString::fromUtf8(*read) : QString{}, titles);
                }
            });
        }
    );
}

QString History::webLink(const QString &hash) const
{
    return commitLink(m_remote, hash);
}

void History::copyHash(const QString &hash) const
{
    QGuiApplication::clipboard()->setText(hash);
}

void History::revertCommit(const QString &hash)
{
    run({QStringLiteral("revert"), QStringLiteral("--no-edit"), hash});
}

void History::cherryPick(const QString &hash)
{
    run({QStringLiteral("cherry-pick"), hash});
}

void History::checkout(const QString &hash)
{
    run({QStringLiteral("switch"), QStringLiteral("--detach"), hash});
}

void History::run(const QStringList &arguments)
{
    m_git.runMerging(m_root, arguments, [this](const Git::Result &result) {
        // Conflicts are resolved in place (the operation's bar).
        if (!result.ok() && !stoppedOnConflicts(result)) {
            emit failed(messageOf(result));
        }
        emit Events::shared().headChanged();
    });
}

QUrl History::urlOf(const QString &path) const
{
    QUrl url{m_root};
    url.setPath(m_root.path() + u'/' + path);
    return url;
}

const CommitRef *History::commit(const QString &hash) const
{
    const auto found{std::ranges::find(m_commits, hash, &CommitRef::hash)};
    return found != m_commits.end() ? &*found : nullptr;
}

qint32 History::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<qint32>(m_commits.size());
}

QVariant History::data(const QModelIndex &index, qint32 role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const CommitRef &commit{m_commits.at(index.row())};
    switch (role) {
    case HashRole:
        return commit.hash;
    case ShortHashRole:
        return commit.shortHash;
    case AuthorRole:
        return commit.author;
    case EmailRole:
        return commit.email;
    case DateRole:
        return QLocale{}.toString(QDateTime::fromSecsSinceEpoch(commit.time), QLocale::ShortFormat);
    case AgoRole:
        return relativeTime(commit.time, QDateTime::currentSecsSinceEpoch());
    case RefsRole:
        return commit.refs;
    case SummaryRole:
        return commit.summary;
    case OpenRole:
        return commit.hash == m_openHash;
    default:
        return {};
    }
}

QHash<qint32, QByteArray> History::roleNames() const
{
    return {
        {HashRole, "hash"},
        {ShortHashRole, "shortHash"},
        {AuthorRole, "author"},
        {EmailRole, "email"},
        {DateRole, "date"},
        {AgoRole, "ago"},
        {RefsRole, "refs"},
        {SummaryRole, "summary"},
        {OpenRole, "open"},
    };
}

} // namespace kode::plugins::git
