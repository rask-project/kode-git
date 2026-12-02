#include "BranchStatus.h"

#include <Kode/Sdk/Workspace.h>

#include <QGuiApplication>

namespace kode::plugins::git
{

BranchStatus::BranchStatus(QObject *parent) : QObject{parent}
{
    constexpr qint32 settle{100};
    m_refresh.setSingleShot(true);
    m_refresh.setInterval(settle);
    connect(&m_refresh, &QTimer::timeout, this, [this] {
        if (m_folder.isEmpty()) {
            return;
        }
        const QUrl folder{m_folder};
        m_git.run(
            m_folder,
            {QStringLiteral("status"),
             QStringLiteral("--porcelain=v2"),
             QStringLiteral("--branch"),
             QStringLiteral("--untracked-files=no")},
            {},
            [this, folder](const Git::Result &result) {
                if (folder != m_folder) {
                    return;
                }
                m_branch = result.ok() ? parseBranch(result.output) : Branch{};
                emit changed();
            }
        );
    });
    if (sdk::Workspace const *const workspace{sdk::Workspace::shared()}) {
        connect(workspace, &sdk::Workspace::documentSaved, this, &BranchStatus::refresh);
        connect(workspace, &sdk::Workspace::activeDocumentChanged, this, &BranchStatus::refresh);
    }
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive) {
            refresh();
        }
    });
}

void BranchStatus::setFolder(const QUrl &folder)
{
    if (folder == m_folder) {
        return;
    }
    m_folder = folder;
    m_branch = {};
    emit folderChanged();
    emit changed();
    refresh();
}

void BranchStatus::refresh()
{
    m_refresh.start();
}

} // namespace kode::plugins::git
