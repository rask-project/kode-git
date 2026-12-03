#pragma once

#include "Git.h"

#include <QObject>
#include <QSet>
#include <QString>
#include <QUrl>
#include <QtQmlIntegration/qqmlintegration.h>

class QJSEngine;
class QQmlEngine;

namespace kode::plugins::git
{

// A conflicted file in Kode's merge editor (Workspace.merge(), docs/GIT.md,
// "The merge editor"): its text as it is (the open document's, unsaved edits
// included); Complete Merge's result written back (the open document edited
// and saved, else the file) and staged: resolved.
class MergeEditor : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
public:
    // No default: QML makes none of its own, create() gives it the shared one.
    explicit MergeEditor(QObject *parent);

    [[nodiscard]] static MergeEditor &shared();
    // QML's: the shared one, not owned by the engine.
    static MergeEditor *create(QQmlEngine *engine, QJSEngine *script);

    Q_INVOKABLE void resolve(const QUrl &file);

signals:
    void failed(const QString &message);

private:
    void completed(const QUrl &file, const QString &text);
    void stage(const QUrl &file);

    Git m_git;
    // Results saved in their open documents, staged once saved.
    QSet<QUrl> m_saving;
};

} // namespace kode::plugins::git
