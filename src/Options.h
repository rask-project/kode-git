#pragma once

#include <QObject>
#include <QString>
#include <QtQmlIntegration/qqmlintegration.h>

class QJSEngine;
class QQmlEngine;

namespace kode::plugins::git
{

// The plugin's settings (Settings > Plugins > Git, docs/GIT.md "Settings"),
// set by the service from Plugin.setting() and read by the C++ side.
class Options : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // The caret line's blame: ${author}, ${ago}, ${date}, ${summary}, ${hash}.
    Q_PROPERTY(QString blameFormat MEMBER m_blameFormat NOTIFY changed)
    // ${ago} as a date (yyyy-MM-dd) instead of "3 days ago".
    Q_PROPERTY(bool absoluteDates MEMBER m_absoluteDates NOTIFY changed)
    // The files' letters and colors in the tree; ignored files dimmed.
    Q_PROPERTY(bool treeStatus MEMBER m_treeStatus NOTIFY changed)
    Q_PROPERTY(bool dimIgnored MEMBER m_dimIgnored NOTIFY changed)
    // Every N minutes, the window's repository fetched; 0: never.
    Q_PROPERTY(qint32 fetchMinutes MEMBER m_fetchMinutes NOTIFY changed)
    Q_PROPERTY(bool confirmDiscard MEMBER m_confirmDiscard NOTIFY changed)
    // Pull rebases instead of fast-forwarding only.
    Q_PROPERTY(bool pullRebase MEMBER m_pullRebase NOTIFY changed)
    // A worktree's Update from Base rebases instead of merging.
    Q_PROPERTY(bool updateByRebase MEMBER m_updateByRebase NOTIFY changed)
    // Where new worktrees go; empty: beside the repository (<repository>-worktrees).
    Q_PROPERTY(QString worktreesFolder MEMBER m_worktreesFolder NOTIFY changed)
    // Accept Current / Incoming / Both above each conflict.
    Q_PROPERTY(bool conflictActions MEMBER m_conflictActions NOTIFY changed)
    // A conflicted file opens in the merge editor instead of in place.
    Q_PROPERTY(bool mergeEditorFirst MEMBER m_mergeEditorFirst NOTIFY changed)
public:
    // No default: QML makes none of its own, create() gives it the shared one.
    explicit Options(QObject *parent);

    [[nodiscard]] static Options &shared();
    // QML's: the shared one, not owned by the engine.
    static Options *create(QQmlEngine *engine, QJSEngine *script);

    [[nodiscard]] QString blameFormat() const { return m_blameFormat; }
    [[nodiscard]] bool absoluteDates() const noexcept { return m_absoluteDates; }
    [[nodiscard]] bool treeStatus() const noexcept { return m_treeStatus; }
    [[nodiscard]] bool dimIgnored() const noexcept { return m_dimIgnored; }
    [[nodiscard]] qint32 fetchMinutes() const noexcept { return m_fetchMinutes; }
    [[nodiscard]] bool pullRebase() const noexcept { return m_pullRebase; }
    [[nodiscard]] bool updateByRebase() const noexcept { return m_updateByRebase; }
    [[nodiscard]] QString worktreesFolder() const { return m_worktreesFolder; }
    [[nodiscard]] bool conflictActions() const noexcept { return m_conflictActions; }
    [[nodiscard]] bool mergeEditorFirst() const noexcept { return m_mergeEditorFirst; }

signals:
    void changed();

private:
    QString m_blameFormat{QStringLiteral("${author}, ${ago} • ${summary}")};
    QString m_worktreesFolder;
    qint32 m_fetchMinutes{0};
    bool m_absoluteDates{false};
    bool m_treeStatus{true};
    bool m_dimIgnored{true};
    bool m_confirmDiscard{true};
    bool m_pullRebase{false};
    bool m_updateByRebase{false};
    bool m_conflictActions{true};
    bool m_mergeEditorFirst{false};
};

} // namespace kode::plugins::git
