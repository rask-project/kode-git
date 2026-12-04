#include "BranchStatus.h"

#include "Events.h"
#include "Options.h"
#include "Remotes.h"

#include <Kode/Sdk/Files.h>
#include <Kode/Sdk/Types.h>
#include <Kode/Sdk/Workspace.h>

#include <QGuiApplication>
#include <QHash>

namespace kode::plugins::git
{

BranchStatus::BranchStatus(QObject *parent) : QObject{parent}
{
    constexpr qint32 settle{100};
    m_refresh.setSingleShot(true);
    m_refresh.setInterval(settle);
    connect(&m_refresh, &QTimer::timeout, this, &BranchStatus::read);
    connect(&m_fetchTimer, &QTimer::timeout, this, &BranchStatus::fetch);
    connect(&Options::shared(), &Options::changed, this, [this] {
        scheduleFetch();
        refresh();
    });
    scheduleFetch();
    if (sdk::Workspace const *const workspace{sdk::Workspace::shared()}) {
        connect(workspace, &sdk::Workspace::documentSaved, this, &BranchStatus::refresh);
        connect(workspace, &sdk::Workspace::activeDocumentChanged, this, &BranchStatus::refresh);
    }
    connect(&Events::shared(), &Events::indexChanged, this, &BranchStatus::refresh);
    connect(&Events::shared(), &Events::headChanged, this, &BranchStatus::refresh);
    connect(&Remotes::shared(), &Remotes::activityChanged, this, [this](const QUrl &root) {
        if (root == m_root) {
            emit activityChanged();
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

namespace
{

// Each machine's git (by its URL's scheme and host): null while asked.
QHash<QString, QVersionNumber> &gitVersions()
{
    static QHash<QString, QVersionNumber> versions;
    return versions;
}

[[nodiscard]] QString machineOf(const QUrl &url)
{
    return url.scheme() + QStringLiteral("://") + url.authority();
}

} // namespace

QString BranchStatus::oldGit() const
{
    const QVersionNumber version{gitVersions().value(machineOf(m_folder))};
    return !version.isNull() && version < leastGit ? version.toString() : QString{};
}

void BranchStatus::checkVersion()
{
    const QString machine{machineOf(m_folder)};
    if (gitVersions().contains(machine)) {
        return;
    }
    gitVersions().insert(machine, {});
    m_git.run(m_folder, {QStringLiteral("version")}, {}, [this, machine](const Git::Result &result) {
        gitVersions().insert(machine, gitVersionOf(result.output));
        emit changed();
    });
}

BranchStatus::~BranchStatus()
{
    decorate({});
    setRoot({});
}

QString BranchStatus::activity() const
{
    return Remotes::shared().activity(m_root);
}

void BranchStatus::scheduleFetch()
{
    constexpr qint32 minute{60 * 1000};
    const qint32 minutes{Options::shared().fetchMinutes()};
    if (minutes <= 0) {
        m_fetchTimer.stop();
        return;
    }
    if (m_fetchTimer.interval() != minutes * minute || !m_fetchTimer.isActive()) {
        m_fetchTimer.start(minutes * minute);
    }
}

void BranchStatus::fetch()
{
    Remotes::shared().run(this, m_root, m_branch, Remotes::Action::Fetch);
}

void BranchStatus::pull()
{
    Remotes::shared().run(this, m_root, m_branch, Remotes::Action::Pull);
}

void BranchStatus::push()
{
    Remotes::shared().run(this, m_root, m_branch, Remotes::Action::Push);
}

void BranchStatus::sync()
{
    Remotes::shared().run(this, m_root, m_branch, Remotes::Action::Sync);
}

void BranchStatus::switchTo(const QString &name)
{
    runSwitch({QStringLiteral("switch"), name});
}

void BranchStatus::create(const QString &name)
{
    runSwitch({QStringLiteral("switch"), QStringLiteral("--create"), name.trimmed()});
}

void BranchStatus::runSwitch(const QStringList &arguments)
{
    if (m_root.isEmpty()) {
        return;
    }
    m_git.run(m_root, arguments, {}, [this](const Git::Result &result) {
        emit Events::shared().headChanged();
        if (!result.ok()) {
            emit failed(
                result.error.trimmed().isEmpty() ? QString::fromUtf8(result.output).trimmed() : result.error.trimmed()
            );
        }
    });
}

void BranchStatus::setRoot(const QUrl &root)
{
    // Watched while known: changes made outside Kode show (Events).
    Events::shared().unwatch(m_root);
    m_root = root;
    Events::shared().watch(m_root);
}

void BranchStatus::setFolder(const QUrl &folder)
{
    if (folder == m_folder) {
        return;
    }
    decorate({});
    m_folder = folder;
    setRoot({});
    m_worktreeName.clear();
    m_branch = {};
    m_changeCount = 0;
    emit folderChanged();
    emit changed();
    refresh();
}

void BranchStatus::refresh()
{
    m_refresh.start();
}

void BranchStatus::read()
{
    if (m_folder.isEmpty()) {
        return;
    }
    const QUrl folder{m_folder};
    const auto status{[this, folder] {
        m_git.run(
            folder,
            {QStringLiteral("status"),
             QStringLiteral("--porcelain=v2"),
             QStringLiteral("--branch"),
             QStringLiteral("-z"),
             QStringLiteral("--untracked-files=normal"),
             QStringLiteral("--ignored")},
            {},
            [this, folder](const Git::Result &result) {
                if (folder != m_folder) {
                    return;
                }
                const Status status{result.ok() ? parseStatus(result.output) : Status{}};
                m_branch = status.branch;
                m_changeCount = std::ranges::count_if(status.files, [](const FileState &file) {
                    return file.kind != FileState::Kind::Ignored;
                });
                decorate(status.files);
                emit changed();
            }
        );
    }};
    if (!m_root.isEmpty()) {
        status();
        return;
    }
    m_git.run(
        folder,
        {QStringLiteral("rev-parse"),
         QStringLiteral("--path-format=absolute"),
         QStringLiteral("--show-toplevel"),
         QStringLiteral("--git-dir"),
         QStringLiteral("--git-common-dir")},
        {},
        [this, folder, status](const Git::Result &root) {
            if (folder != m_folder || !root.ok()) {
                return;
            }
            const QStringList lines{QString::fromUtf8(root.output).trimmed().split(u'\n')};
            QUrl found{folder};
            found.setPath(lines.value(0));
            // A linked worktree's own git folder is not the repository's.
            m_worktreeName =
                lines.size() == 3 && lines.at(1) != lines.at(2) ? lines.at(0).section(u'/', -1) : QString{};
            setRoot(found);
            checkVersion();
            status();
        }
    );
}

void BranchStatus::decorate(const QList<FileState> &files)
{
    if (m_root.isEmpty()) {
        return;
    }
    QList<sdk::FileDecoration> decorations;
    decorations.reserve(files.size());
    // The strongest first: a folder's dot takes its first file's color.
    QList<FileState> ordered{files};
    std::ranges::stable_sort(ordered, {}, [](const FileState &file) {
        return file.kind == FileState::Kind::Conflicted ? 0 : (file.kind == FileState::Kind::Modified ? 1 : 2);
    });
    const Options &options{Options::shared()};
    for (const FileState &file : ordered) {
        const bool ignored{file.kind == FileState::Kind::Ignored};
        if (!options.treeStatus() || (ignored && !options.dimIgnored())) {
            continue;
        }
        const Look look{lookOf(file.kind)};
        QString path{file.path};
        if (path.endsWith(u'/')) {
            path.chop(1);
        }
        decorations.append({
            .path = path,
            .letter = look.letter,
            .color = look.color,
            .flags = ignored ? sdk::FileDecoration::Dimmed : 0U,
        });
    }
    sdk::Files::decorate(m_root, decorations);
}

} // namespace kode::plugins::git
