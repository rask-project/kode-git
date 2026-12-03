#include "Events.h"

#include <QCoreApplication>

#include <memory>

namespace kode::plugins::git
{

namespace
{

[[nodiscard]] QUrl inFolder(const QUrl &folder, const QString &name)
{
    QUrl url{folder};
    url.setPath(folder.path() + u'/' + name);
    return url;
}

const QStringList
    headCommit{QStringLiteral("rev-parse"), QStringLiteral("-q"), QStringLiteral("--verify"), QStringLiteral("HEAD")};

} // namespace

Events::Events(QObject *parent) : QObject{parent}
{
    // git writes several files for one change (a lock, then a rename).
    constexpr qint32 settleMilliseconds{150};
    m_settle.setSingleShot(true);
    m_settle.setInterval(settleMilliseconds);
    connect(&m_settle, &QTimer::timeout, this, &Events::settle);
    connect(&m_watch, &sdk::FileWatch::changed, &m_settle, qOverload<>(&QTimer::start));
}

void Events::askLines(const QUrl &file, qint32 first, qint32 last)
{
    m_lines = Lines{.file = file, .first = first, .last = last};
    emit linesAsked();
}

std::optional<Events::Lines> Events::takeLines()
{
    return std::exchange(m_lines, std::nullopt);
}

Events &Events::shared()
{
    // The application's child: gone with it.
    static Events *const instance{std::make_unique<Events>(QCoreApplication::instance()).release()};
    return *instance;
}

void Events::watch(const QUrl &root)
{
    if (root.isEmpty() || ++m_watched[root].count > 1) {
        return;
    }
    readGitFolder(root);
}

void Events::unwatch(const QUrl &root)
{
    const auto watched{m_watched.find(root)};
    if (watched == m_watched.end() || --watched->count > 0) {
        return;
    }
    m_watched.erase(watched);
    updateUrls();
}

void Events::readGitFolder(const QUrl &root)
{
    m_git.run(
        root,
        {QStringLiteral("rev-parse"), QStringLiteral("--absolute-git-dir")},
        {},
        [this, root](const Git::Result &result) {
            const auto watched{m_watched.find(root)};
            if (watched == m_watched.end() || !result.ok()) {
                return;
            }
            watched->gitFolder = root;
            watched->gitFolder.setPath(QString::fromUtf8(result.output).trimmed());
            updateUrls();
            m_git.run(root, headCommit, {}, [this, root](const Git::Result &head) {
                if (const auto found{m_watched.find(root)}; found != m_watched.end()) {
                    found->head = QString::fromUtf8(head.output).trimmed();
                }
            });
        }
    );
}

void Events::updateUrls()
{
    QList<QUrl> urls;
    for (const Watched &watched : std::as_const(m_watched)) {
        if (!watched.gitFolder.isEmpty()) {
            // The folder: the index and HEAD replaced; logs/HEAD: each commit, checkout, reset.
            urls.append({watched.gitFolder, inFolder(watched.gitFolder, QStringLiteral("logs/HEAD"))});
        }
    }
    m_watch.setUrls(urls);
}

void Events::settle()
{
    emit indexChanged();
    const QList<QUrl> roots{m_watched.keys()};
    for (const QUrl &root : roots) {
        m_git.run(root, headCommit, {}, [this, root](const Git::Result &result) {
            const auto watched{m_watched.find(root)};
            if (watched == m_watched.end()) {
                return;
            }
            const QString head{QString::fromUtf8(result.output).trimmed()};
            if (head != watched->head) {
                watched->head = head;
                emit headChanged();
            }
        });
    }
}

} // namespace kode::plugins::git
