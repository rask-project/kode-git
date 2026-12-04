#pragma once

#include "ConflictText.h"
#include "Git.h"

#include <QObject>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QUrl>
#include <QtQmlIntegration/qqmlintegration.h>

namespace kode::sdk
{
class DocumentRef;
} // namespace kode::sdk

namespace kode::plugins::git
{

// The conflicts git left in the active document (docs/GIT.md, "Conflicts"):
// each block's parts tinted (current, base, incoming), links on its first
// line (Accept Current / Incoming / Both, Compare Changes, as VS Code's) and
// the one at the caret resolved by a side, or all of them, the caret taken
// to the next or previous one; once none is left in a file git still has
// unmerged, Mark as Resolved over its first line (saved, then staged).
class Conflicts : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    // The active document's blocks.
    Q_PROPERTY(qint32 count READ count NOTIFY countChanged)
    // The active view's caret is in a block (the editor's menu offers Accept there).
    Q_PROPERTY(bool atConflict READ atConflict NOTIFY atConflictChanged)
public:
    explicit Conflicts(QObject *parent = nullptr);

    [[nodiscard]] qint32 count() const noexcept { return static_cast<qint32>(m_conflicts.size()); }
    [[nodiscard]] bool atConflict() const noexcept { return (m_resolvable & AtConflict) != 0U; }

    Q_INVOKABLE void acceptCurrent();
    Q_INVOKABLE void acceptIncoming();
    Q_INVOKABLE void acceptBoth();
    // Every block of the active document by one side, one undo step.
    Q_INVOKABLE void acceptAllCurrent();
    Q_INVOKABLE void acceptAllIncoming();
    Q_INVOKABLE void acceptAllBoth();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();

signals:
    void countChanged();
    void atConflictChanged();

private:
    void follow(sdk::DocumentRef *document);
    void followView();
    // Whether the active view's caret is in a block.
    void updateAt();
    // `force`: decorated anyway (a document followed again may carry the links and bands it had).
    void scan(bool force = false);
    void accept(ConflictSide side);
    void acceptAll(ConflictSide side);
    // Whether git still has the active document's file unmerged, both sides there: Mark as Resolved.
    void checkUnmerged();
    void decorate(sdk::DocumentRef *document) const;
    void markResolved(sdk::DocumentRef *document);
    void stageResolved(const QUrl &file);
    void go(bool forward);
    // A link on a block's first line clicked.
    void triggered(qint64 line, const QString &key);

    Git m_git;
    QTimer m_scanTimer;
    QPointer<sdk::DocumentRef> m_document;
    QList<Conflict> m_conflicts;
    // Files seen with conflicts: those Mark as Resolved may be for.
    QSet<QUrl> m_seen;
    QMetaObject::Connection m_changed;
    QMetaObject::Connection m_state;
    QMetaObject::Connection m_selection;
    // Its file unmerged in git with no block left: Mark as Resolved shown; asked of git.
    static constexpr quint32 Resolvable{1U};
    static constexpr quint32 Checked{2U};
    static constexpr quint32 AtConflict{4U};
    quint32 m_resolvable{0U};
};

} // namespace kode::plugins::git
