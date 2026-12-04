#include "Repository.h"

#include "Events.h"
#include "Remotes.h"

#include <Kode/Sdk/Files.h>
#include <Kode/Sdk/Workspace.h>

#include <QGuiApplication>
#include <QPointer>

#include <algorithm>
#include <memory>

namespace kode::plugins::git
{

namespace
{

// Paths as git takes them from stdin: NUL after each.
[[nodiscard]] QByteArray pathList(const QStringList &paths)
{
    QByteArray list;
    for (const QString &path : paths) {
        list.append(path.toUtf8());
        list.append('\0');
    }
    return list;
}

// Paths are names, never patterns ("*.cpp" is a file's name).
[[nodiscard]] QStringList literally(QStringList arguments)
{
    arguments.prepend(QStringLiteral("--literal-pathspecs"));
    arguments.append({QStringLiteral("--pathspec-from-file=-"), QStringLiteral("--pathspec-file-nul")});
    return arguments;
}

[[nodiscard]] QString fullMessageOf(const Git::Result &result)
{
    const QString output{QString::fromUtf8(result.output).trimmed()};
    if (result.error.isEmpty()) {
        return output;
    }
    return output.isEmpty() ? result.error : output + u'\n' + result.error;
}

} // namespace

Repository::Repository(QObject *parent) : QAbstractListModel{parent}
{
    constexpr qint32 settle{100};
    m_refresh.setSingleShot(true);
    m_refresh.setInterval(settle);
    connect(&m_refresh, &QTimer::timeout, this, &Repository::read);
    if (sdk::Workspace const *const workspace{sdk::Workspace::shared()}) {
        connect(workspace, &sdk::Workspace::documentSaved, this, &Repository::refresh);
    }
    connect(&Events::shared(), &Events::indexChanged, this, &Repository::refresh);
    connect(&Remotes::shared(), &Remotes::activityChanged, this, [this](const QUrl &root) {
        if (root == m_root) {
            emit busyChanged();
        }
    });
    connect(&Remotes::shared(), &Remotes::failed, this, [this](const QObject *requester, const QString &message) {
        if (requester == this) {
            emit failed(message);
        }
    });
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive) {
            refresh();
        }
    });
}

void Repository::setFolder(const QUrl &folder)
{
    if (folder == m_folder) {
        return;
    }
    m_folder = folder;
    m_root.clear();
    m_branch = {};
    m_files.clear();
    rebuild();
    emit folderChanged();
    refresh();
}

qint32 Repository::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<qint32>(m_rows.size());
}

QVariant Repository::data(const QModelIndex &index, qint32 role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const Row &row{m_rows.at(index.row())};
    switch (role) {
    case PathRole:
        return row.path;
    case NameRole:
        return row.name;
    case FolderRole:
        return row.folder;
    case LetterRole:
        return row.letter;
    case ColorRole:
        return row.color;
    case CountRole:
        return row.count;
    case GroupRole:
        return static_cast<qint32>(row.group);
    case IsGroupRole:
        return row.isGroup;
    case CollapsedRole:
        return row.collapsed;
    case DeletionRole:
        return row.deletion;
    default:
        return {};
    }
}

QHash<qint32, QByteArray> Repository::roleNames() const
{
    return {
        {PathRole, "path"},
        {NameRole, "name"},
        {FolderRole, "folder"},
        {LetterRole, "letter"},
        {ColorRole, "color"},
        {CountRole, "count"},
        {GroupRole, "group"},
        {IsGroupRole, "isGroup"},
        {CollapsedRole, "collapsed"},
        {DeletionRole, "deletion"},
    };
}

void Repository::refresh()
{
    m_refresh.start();
}

void Repository::read()
{
    if (m_folder.isEmpty()) {
        return;
    }
    // One read at a time: another asked meanwhile follows it.
    if (m_reading != 0U) {
        m_reading = 2U;
        return;
    }
    m_reading = 1U;
    if (known()) {
        readStatus();
        return;
    }
    const QUrl folder{m_folder};
    m_git.run(
        folder,
        {QStringLiteral("rev-parse"), QStringLiteral("--show-toplevel")},
        {},
        [this, folder](const Git::Result &root) {
            if (folder != m_folder) {
                m_reading = 0U;
                read();
                return;
            }
            if (!root.ok()) {
                m_reading = 0U;
                emit changed();
                return;
            }
            m_root = folder;
            m_root.setPath(QString::fromUtf8(root.output).trimmed());
            readStatus();
        }
    );
}

void Repository::readStatus()
{
    const QUrl root{m_root};
    m_git.run(
        root,
        {QStringLiteral("status"),
         QStringLiteral("--porcelain=v2"),
         QStringLiteral("--branch"),
         QStringLiteral("-z"),
         QStringLiteral("--untracked-files=all")},
        {},
        [this, root](const Git::Result &result) {
            const bool again{m_reading == 2U || root != m_root};
            m_reading = 0U;
            if (root == m_root && result.ok()) {
                Status status{parseStatus(result.output)};
                m_branch = status.branch;
                m_files = std::move(status.files);
                rebuild();
            }
            if (again) {
                read();
            }
        }
    );
}

void Repository::rebuild()
{
    beginResetModel();
    m_rows = rowsOf(m_files, m_collapsed);
    endResetModel();
    m_changeCount = m_files.size();
    m_stagedCount = std::ranges::count_if(m_files, &FileState::isStaged);
    m_conflictCount = std::ranges::count(m_files, FileState::Kind::Conflicted, &FileState::kind);
    emit changed();
}

void Repository::toggle(qint32 group)
{
    if (group < 0 || group >= groupCount) {
        return;
    }
    m_collapsed ^= 1U << static_cast<quint32>(group);
    rebuild();
}

QStringList Repository::pathsIn(qint32 group) const
{
    if (group < 0 || group >= groupCount) {
        return {};
    }
    return git::pathsIn(m_files, static_cast<Group>(group));
}

void Repository::open(const QString &path) const
{
    if (sdk::Workspace *const workspace{sdk::Workspace::shared()}; workspace != nullptr && known()) {
        workspace->open(urlOf(path));
    }
}

void Repository::compare(const QString &path, qint32 group)
{
    sdk::Workspace *const workspace{sdk::Workspace::shared()};
    const bool staged{group == static_cast<qint32>(Group::Staged)};
    if (workspace == nullptr || !known() || (!staged && group != static_cast<qint32>(Group::Changes))) {
        open(path);
        return;
    }
    const QUrl file{urlOf(path)};
    // A blob's text; none when it is not there (a new file, a deleted one).
    const auto blob{[](const Git::Result &result) { return result.ok() ? QString::fromUtf8(result.output) : QString{}; }
    };
    const QPointer<sdk::Workspace> shown{workspace};
    m_git.run(
        m_root,
        {QStringLiteral("cat-file"), QStringLiteral("blob"), QStringLiteral(":") + path},
        {},
        [this, file, staged, path, blob, shown](const Git::Result &index) {
            const QString indexText{blob(index)};
            if (shown == nullptr) {
                return;
            }
            if (!staged) {
                sdk::Files::read(file, this, [file, indexText, shown](const std::expected<QByteArray, QString> &read) {
                    if (shown != nullptr) {
                        shown->compare(
                            file,
                            indexText,
                            read ? QString::fromUtf8(*read) : QString{},
                            {tr("Index"), tr("Working Tree")}
                        );
                    }
                });
                return;
            }
            m_git.run(
                m_root,
                {QStringLiteral("cat-file"), QStringLiteral("blob"), QStringLiteral("HEAD:") + path},
                {},
                [file, indexText, blob, shown](const Git::Result &head) {
                    if (shown != nullptr) {
                        shown->compare(file, blob(head), indexText, {QStringLiteral("HEAD"), tr("Index")});
                    }
                }
            );
        }
    );
}

void Repository::stage(const QStringList &paths)
{
    // `add` stages a deleted file's removal too.
    runOnPaths({QStringLiteral("add")}, paths);
}

void Repository::markResolved(const QStringList &paths)
{
    if (paths.isEmpty()) {
        return;
    }
    // The files as they are on disk, whatever the index holds; 1: none matched.
    QStringList arguments{
        QStringLiteral("grep"),
        QStringLiteral("--no-index"),
        QStringLiteral("-l"),
        QStringLiteral("-E"),
        QStringLiteral("-e"),
        QStringLiteral("^(<{7}|>{7})( |$)"),
        QStringLiteral("--"),
    };
    arguments.append(paths);
    if (!known()) {
        return;
    }
    m_git.run(m_root, arguments, {}, [this, paths](const Git::Result &result) {
        const QStringList left{QString::fromUtf8(result.output).split(u'\n', Qt::SkipEmptyParts)};
        if (result.ok() && !left.isEmpty()) {
            emit markersLeft(left, paths);
            return;
        }
        stage(paths);
    });
}

void Repository::remove(const QStringList &paths)
{
    runOnPaths({QStringLiteral("rm"), QStringLiteral("-q")}, paths);
}

void Repository::unstage(const QStringList &paths)
{
    // Before the first commit there is no HEAD to restore from.
    runOnPaths(
        m_branch.noCommits() ? QStringList{QStringLiteral("rm"), QStringLiteral("--cached"), QStringLiteral("-q")}
                             : QStringList{QStringLiteral("restore"), QStringLiteral("--staged")},
        paths
    );
}

void Repository::discard(const QStringList &paths)
{
    QStringList tracked;
    QStringList untracked;
    for (const QString &path : paths) {
        const auto found{std::ranges::find(m_files, path, &FileState::path)};
        (found != m_files.end() && found->kind == FileState::Kind::Untracked ? untracked : tracked).append(path);
    }
    if (!tracked.isEmpty()) {
        runOnPaths({QStringLiteral("restore"), QStringLiteral("--worktree")}, tracked);
    }
    for (const QString &path : untracked) {
        ++m_busy;
        emit busyChanged();
        sdk::Files::trash(urlOf(path), this, [this](const std::expected<void, QString> &trashed) {
            --m_busy;
            emit busyChanged();
            if (!trashed) {
                emit failed(trashed.error());
            }
            refresh();
        });
    }
}

void Repository::commit(const QString &message, quint32 options)
{
    const bool amend{(options & Amend) != 0U};
    if (message.trimmed().isEmpty() && !amend) {
        emit failed(tr("Enter a message for the commit."));
        return;
    }
    QStringList arguments{QStringLiteral("commit")};
    if (amend) {
        arguments.append(QStringLiteral("--amend"));
    }
    if ((options & SignOff) != 0U) {
        arguments.append(QStringLiteral("--signoff"));
    }
    if ((options & All) != 0U) {
        arguments.append(QStringLiteral("--all"));
    }
    // An amend without a new message keeps the last one.
    arguments.append(
        message.trimmed().isEmpty() ? QStringList{QStringLiteral("--no-edit")} : QStringList{QStringLiteral("--file=-")}
    );
    run(arguments, message.toUtf8(), [this](const Git::Result &result) {
        if (!result.ok()) {
            emit failed(fullMessageOf(result));
            return;
        }
        emit committed();
        emit Events::shared().headChanged();
    });
}

void Repository::readLastMessage()
{
    if (!known()) {
        return;
    }
    m_git.run(
        m_root,
        {QStringLiteral("log"), QStringLiteral("-1"), QStringLiteral("--format=%B")},
        {},
        [this](const Git::Result &result) {
            if (result.ok()) {
                emit lastMessageRead(QString::fromUtf8(result.output).trimmed());
            }
        }
    );
}

void Repository::runOnPaths(QStringList arguments, const QStringList &paths)
{
    if (paths.isEmpty()) {
        return;
    }
    run(literally(std::move(arguments)), pathList(paths), [this](const Git::Result &result) {
        if (!result.ok()) {
            emit failed(fullMessageOf(result));
        }
    });
}

void Repository::run(
    const QStringList &arguments,
    const QByteArray &input,
    std::function<void(const Git::Result &)> done
)
{
    if (!known()) {
        return;
    }
    ++m_busy;
    emit busyChanged();
    m_git.run(m_root, arguments, input, [this, done = std::move(done)](const Git::Result &result) {
        --m_busy;
        emit busyChanged();
        done(result);
        finish(result);
    });
}

void Repository::fetch()
{
    Remotes::shared().run(this, m_root, m_branch, Remotes::Action::Fetch);
}

void Repository::pull()
{
    Remotes::shared().run(this, m_root, m_branch, Remotes::Action::Pull);
}

void Repository::push()
{
    Remotes::shared().run(this, m_root, m_branch, Remotes::Action::Push);
}

void Repository::sync()
{
    Remotes::shared().run(this, m_root, m_branch, Remotes::Action::Sync);
}

QString Repository::activity() const
{
    return Remotes::shared().activity(m_root);
}

void Repository::finish(const Git::Result & /*result*/)
{
    // Every view of the repository reads it again (this one too).
    emit Events::shared().indexChanged();
}

QUrl Repository::urlOf(const QString &path) const
{
    QUrl url{m_root};
    url.setPath(m_root.path() + u'/' + path);
    return url;
}

} // namespace kode::plugins::git
