#pragma once

#include "ConflictText.h"

#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QtQmlIntegration/qqmlintegration.h>

namespace kode::sdk
{
class DocumentRef;
} // namespace kode::sdk

namespace kode::plugins::git
{

// The conflicts git left in the active document (docs/GIT.md, "Conflicts"):
// each block's parts tinted (current, base, incoming), links on its first
// line (Accept Current / Incoming / Both, as VS Code's) and the one at the
// caret resolved by a side, the caret taken to the next or previous one.
class Conflicts : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    // The active document's blocks.
    Q_PROPERTY(qint32 count READ count NOTIFY countChanged)
public:
    explicit Conflicts(QObject *parent = nullptr);

    [[nodiscard]] qint32 count() const noexcept { return static_cast<qint32>(m_conflicts.size()); }

    Q_INVOKABLE void acceptCurrent();
    Q_INVOKABLE void acceptIncoming();
    Q_INVOKABLE void acceptBoth();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();

signals:
    void countChanged();

private:
    void follow(sdk::DocumentRef *document);
    // `force`: decorated anyway (a document followed again may carry the links and bands it had).
    void scan(bool force = false);
    void accept(ConflictSide side);
    void go(bool forward);
    // A link on a block's first line clicked.
    void triggered(qint64 line, const QString &key);

    QTimer m_scanTimer;
    QPointer<sdk::DocumentRef> m_document;
    QList<Conflict> m_conflicts;
    QMetaObject::Connection m_changed;
    QMetaObject::Connection m_state;
};

} // namespace kode::plugins::git
