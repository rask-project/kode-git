#pragma once

#include "Git.h"
#include "Operation.h"

#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QtQmlIntegration/qqmlintegration.h>

namespace kode::plugins::git
{

// What git stopped in the middle of (docs/GIT.md, "Conflicts"): a merge,
// rebase, cherry-pick or revert, read from the repository's git folder
// whenever it changes; its Continue, Skip and Abort.
class RepositoryState : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QUrl root READ root WRITE setRoot NOTIFY rootChanged)
    // None while nothing is under way.
    Q_PROPERTY(Kind operation READ operation NOTIFY changed)
    // "Merging feature into main", "Rebasing topic onto a1b2c3d".
    Q_PROPERTY(QString title READ title NOTIFY changed)
    // A rebase's "3 of 7"; empty otherwise.
    Q_PROPERTY(QString progress READ progress NOTIFY changed)
    // The status bar's word for it: "MERGING", "REBASING 3/7".
    Q_PROPERTY(QString badge READ badge NOTIFY changed)
    Q_PROPERTY(bool canSkip READ canSkip NOTIFY changed)
    // A step running.
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    enum class Kind : quint8 {
        None = static_cast<quint8>(Operation::None),
        Merge = static_cast<quint8>(Operation::Merge),
        Rebase = static_cast<quint8>(Operation::Rebase),
        CherryPick = static_cast<quint8>(Operation::CherryPick),
        Revert = static_cast<quint8>(Operation::Revert),
    };
    Q_ENUM(Kind)

    explicit RepositoryState(QObject *parent = nullptr);

    [[nodiscard]] QUrl root() const { return m_root; }
    void setRoot(const QUrl &root);
    [[nodiscard]] Kind operation() const noexcept { return static_cast<Kind>(m_state.operation); }
    [[nodiscard]] QString title() const;
    [[nodiscard]] QString progress() const;
    [[nodiscard]] QString badge() const;
    [[nodiscard]] bool canSkip() const noexcept;
    [[nodiscard]] bool busy() const noexcept { return m_busy != 0U; }

    Q_INVOKABLE void continueOperation();
    Q_INVOKABLE void skip();
    Q_INVOKABLE void abort();

signals:
    void rootChanged();
    void changed();
    void busyChanged();
    void failed(const QString &message);

private:
    void read();
    void readFiles(const QStringList &entries);
    void apply(const OperationState &state);
    void run(OperationStep step);
    [[nodiscard]] QUrl inGitFolder(const QString &name) const;

    Git m_git;
    QTimer m_refresh;
    QUrl m_root;
    QUrl m_gitFolder;
    OperationState m_state;
    // The files of a read under way.
    QStringList m_entries;
    QList<QByteArray> m_texts;
    // Drops a read for an older root, and files read for an older listing.
    quint64 m_generation{0};
    quint64 m_readSerial{0};
    qsizetype m_left{0};
    quint8 m_busy{0U};
};

} // namespace kode::plugins::git
