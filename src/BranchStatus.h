#pragma once

#include "Git.h"
#include "Status.h"

#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QtQmlIntegration/qqmlintegration.h>

namespace kode::plugins::git
{

// A folder's branch, as the status bar shows it: its name (the commit when
// detached), ahead and behind its upstream, whether the work tree has
// changes; and its files' states in the sidebar's tree (Files::decorate()).
// Read again when the folder changes, a document is saved or becomes
// active, a change is staged, and Kode comes back to the front.
class BranchStatus : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QUrl folder READ folder WRITE setFolder NOTIFY folderChanged)
    // The folder is in a repository.
    Q_PROPERTY(bool repository READ repository NOTIFY changed)
    Q_PROPERTY(QString name READ name NOTIFY changed)
    Q_PROPERTY(bool detached READ detached NOTIFY changed)
    Q_PROPERTY(qint64 ahead READ ahead NOTIFY changed)
    Q_PROPERTY(qint64 behind READ behind NOTIFY changed)
    Q_PROPERTY(bool hasUpstream READ hasUpstream NOTIFY changed)
    Q_PROPERTY(bool hasChanges READ hasChanges NOTIFY changed)
    // The files changed, staged or not, untracked too (not ignored): the Git page's badge.
    Q_PROPERTY(qint64 changeCount READ changeCount NOTIFY changed)
    // The repository's root, once known (Branches' for the menu).
    Q_PROPERTY(QUrl root READ root NOTIFY changed)
    // The worktree's folder name when it is not the repository's main one; empty otherwise.
    Q_PROPERTY(QString worktreeName READ worktreeName NOTIFY changed)
    // A fetch, pull or push under way ("Pushing…"); empty: none.
    Q_PROPERTY(QString activity READ activity NOTIFY activityChanged)
    // The folder's git when older than the plugin needs ("2.20.1"); empty: recent enough, or not known yet.
    Q_PROPERTY(QString oldGit READ oldGit NOTIFY changed)
public:
    explicit BranchStatus(QObject *parent = nullptr);
    ~BranchStatus() override;
    BranchStatus(const BranchStatus &) = delete;
    BranchStatus &operator=(const BranchStatus &) = delete;
    BranchStatus(BranchStatus &&) = delete;
    BranchStatus &operator=(BranchStatus &&) = delete;

    [[nodiscard]] QUrl folder() const { return m_folder; }
    void setFolder(const QUrl &folder);
    [[nodiscard]] bool repository() const noexcept { return !m_branch.name.isEmpty(); }
    [[nodiscard]] QString name() const { return m_branch.name; }
    [[nodiscard]] bool detached() const noexcept { return m_branch.detached(); }
    [[nodiscard]] qint64 ahead() const noexcept { return m_branch.ahead; }
    [[nodiscard]] qint64 behind() const noexcept { return m_branch.behind; }
    [[nodiscard]] bool hasUpstream() const noexcept { return m_branch.hasUpstream(); }
    [[nodiscard]] bool hasChanges() const noexcept { return m_branch.hasChanges(); }
    [[nodiscard]] qint64 changeCount() const noexcept { return m_changeCount; }
    [[nodiscard]] QUrl root() const { return m_root; }
    [[nodiscard]] QString worktreeName() const { return m_worktreeName; }
    [[nodiscard]] QString activity() const;
    [[nodiscard]] QString oldGit() const;

    Q_INVOKABLE void refresh();
    // Remotes' fetch, pull, push (publish without an upstream), sync.
    Q_INVOKABLE void fetch();
    Q_INVOKABLE void pull();
    Q_INVOKABLE void push();
    Q_INVOKABLE void sync();
    // A local branch checked out; a new one made and checked out (the status bar's menu).
    Q_INVOKABLE void switchTo(const QString &name);
    Q_INVOKABLE void create(const QString &name);

signals:
    void folderChanged();
    void changed();
    void activityChanged();
    void failed(const QString &message);

private:
    void setRoot(const QUrl &root);
    void read();
    void decorate(const QList<FileState> &files);
    void runSwitch(const QStringList &arguments);
    // Options' fetchMinutes: the window's repository fetched that often.
    void scheduleFetch();
    // `git version` where the folder is, once per machine (here, or a host).
    void checkVersion();

    Git m_git;
    // Several reasons at once read it once.
    QTimer m_refresh;
    QTimer m_fetchTimer;
    QUrl m_folder;
    // The repository's root, once known; its tree decorated.
    QUrl m_root;
    QString m_worktreeName;
    Branch m_branch;
    qint64 m_changeCount{0};
};

} // namespace kode::plugins::git
