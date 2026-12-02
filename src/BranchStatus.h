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

    Q_INVOKABLE void refresh();

signals:
    void folderChanged();
    void changed();

private:
    void setRoot(const QUrl &root);
    void read();
    void decorate(const QList<FileState> &files);

    Git m_git;
    // Several reasons at once read it once.
    QTimer m_refresh;
    QUrl m_folder;
    // The repository's root, once known; its tree decorated.
    QUrl m_root;
    Branch m_branch;
};

} // namespace kode::plugins::git
