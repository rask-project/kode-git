#include "MergeEditor.h"

#include "Events.h"

#include <Kode/Sdk/DocumentRef.h>
#include <Kode/Sdk/Files.h>
#include <Kode/Sdk/Types.h>
#include <Kode/Sdk/Workspace.h>

#include <QCoreApplication>
#include <QJSEngine>
#include <QPointer>

#include <memory>

namespace kode::plugins::git
{

MergeEditor::MergeEditor(QObject *parent) : QObject{parent}
{
    if (sdk::Workspace const *const workspace{sdk::Workspace::shared()}) {
        connect(workspace, &sdk::Workspace::mergeCompleted, this, &MergeEditor::completed);
        connect(workspace, &sdk::Workspace::documentSaved, this, [this](const sdk::DocumentRef *document) {
            if (document != nullptr && m_saving.remove(document->url())) {
                stage(document->url());
            }
        });
    }
}

MergeEditor &MergeEditor::shared()
{
    // The application's child: gone with it.
    static MergeEditor *const instance{std::make_unique<MergeEditor>(QCoreApplication::instance()).release()};
    return *instance;
}

MergeEditor *MergeEditor::create(QQmlEngine * /*engine*/, QJSEngine * /*script*/)
{
    MergeEditor *const editor{&shared()};
    QJSEngine::setObjectOwnership(editor, QJSEngine::CppOwnership);
    return editor;
}

void MergeEditor::resolve(const QUrl &file)
{
    sdk::Workspace *const workspace{sdk::Workspace::shared()};
    if (workspace == nullptr || file.isEmpty()) {
        return;
    }
    if (sdk::DocumentRef const *const document{workspace->document(file)};
        document != nullptr && !document->loading()) {
        workspace->merge(file, document->text());
        return;
    }
    const QPointer<sdk::Workspace> shown{workspace};
    sdk::Files::read(file, this, [this, shown, file](std::expected<QByteArray, QString> bytes) {
        if (!bytes) {
            emit failed(bytes.error());
            return;
        }
        if (shown != nullptr) {
            shown->merge(file, QString::fromUtf8(*bytes));
        }
    });
}

void MergeEditor::completed(const QUrl &file, const QString &text)
{
    sdk::Workspace const *const workspace{sdk::Workspace::shared()};
    sdk::DocumentRef *const document{workspace != nullptr ? workspace->document(file) : nullptr};
    if (document == nullptr || document->loading()) {
        sdk::Files::write(file, text.toUtf8(), this, [this, file](std::expected<void, QString> written) {
            if (!written) {
                emit failed(written.error());
                return;
            }
            stage(file);
        });
        return;
    }
    // The open document takes it in one undo step, then is saved; staged once it is.
    const sdk::Edit all{.position = 0, .count = document->length(), .text = text};
    if (!document->applyEdits(QList<sdk::Edit>{all}, document->version())) {
        emit failed(tr("“%1” could not take the result.").arg(file.fileName()));
        return;
    }
    m_saving.insert(file);
    if (!document->save()) {
        m_saving.remove(file);
        emit failed(tr("“%1” could not be saved.").arg(file.fileName()));
    }
}

void MergeEditor::stage(const QUrl &file)
{
    QUrl folder{file};
    folder.setPath(file.path().section(u'/', 0, -2));
    m_git.run(
        folder,
        {QStringLiteral("add"), QStringLiteral("--"), file.fileName()},
        {},
        [this](const Git::Result &result) {
            emit Events::shared().indexChanged();
            if (!result.ok()) {
                emit failed(messageOf(result));
            }
        }
    );
}

} // namespace kode::plugins::git
