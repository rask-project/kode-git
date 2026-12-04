#pragma once

#include "Git.h"
#include "Hunks.h"

#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariantMap>
#include <QWindow>
#include <QtQmlIntegration/qqmlintegration.h>

#include <vector>

namespace kode::sdk
{
class DocumentRef;
} // namespace kode::sdk

namespace kode::plugins::git
{

// The changed lines of the documents in view against the index, as the
// gutter shows them (docs/GIT.md, section 4): the index's text (`git show
// :<path>`) read as a document comes into view and again when Kode comes
// back to the front, diffed with the document's text (Kode's Diff, off the
// GUI thread) a moment after each edit. A mark's tip shows the change, with
// Revert (the index's lines back, one undo step) and Stage (`git apply --cached`).
class Changes : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    // The gutter's marks shown.
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY optionsChanged)
    // The Component shown for a clicked mark (made with `line`).
    Q_PROPERTY(QObject *tip READ tip WRITE setTip NOTIFY optionsChanged)
public:
    explicit Changes(QObject *parent = nullptr);

    [[nodiscard]] bool enabled() const noexcept { return m_enabled != 0U; }
    void setEnabled(bool enabled);
    [[nodiscard]] QObject *tip() const { return m_tip; }
    void setTip(QObject *tip);

    // The active document's change marked on `line`: {first, count (its
    // lines now), removed (the index's text it replaced), kind ("added",
    // "changed", "removed"), index, total}; empty: none.
    Q_INVOKABLE [[nodiscard]] QVariantMap changeAt(qint64 line) const;
    // That change undone, or staged; false: it is gone, or failed (failed()).
    Q_INVOKABLE bool revert(qint64 line);
    Q_INVOKABLE void stage(qint64 line);
    // The active document's whole text into the index, as edited (unsaved
    // lines too, as a change's Stage), new files added.
    Q_INVOKABLE void stageFile();
    // The active editor's selected lines of its changes into the index (the caret's line without a selection).
    Q_INVOKABLE void stageSelection();
    // The line of the change `step` changes away from the one marked on `line` (round the ends); -1: none.
    Q_INVOKABLE [[nodiscard]] qint64 changeLine(qint64 line, qint32 step) const;
    // The active editor's caret on `line`.
    Q_INVOKABLE void goTo(qint64 line) const;
    // Line History of the active editor's selected lines (the caret's line without a selection).
    Q_INVOKABLE void lineHistory();
    // The active document as edited against its file at `revision` (a
    // branch, tag or commit; empty: the index), side by side in Kode's DiffView.
    Q_INVOKABLE void compareWith(const QString &revision);
    // The window in front, for a prompt's sheet.
    Q_INVOKABLE [[nodiscard]] QWindow *focusWindow() const;

signals:
    // Line History was asked (here or by blame's tip): the Git page shows it.
    void linesAsked();
    void optionsChanged();
    void staged(qint64 line);
    void failed(const QString &message);

private:
    struct Entry {
        static constexpr quint64 Known{1U};
        static constexpr quint64 Tracked{2U};
        static constexpr quint64 Reading{4U};

        QPointer<sdk::DocumentRef> document;
        // From the repository's root.
        QString path;
        QString base;
        QList<Hunk> hunks;
        quint64 flags{0U};
    };

    void follow(sdk::DocumentRef *document);
    void readBase(Entry &entry);
    void diff(const sdk::DocumentRef *document);
    void diffScheduled();
    void show(const Entry &entry) const;
    // `text` as the index's version of `name` (in `folder`), its mode kept, new files added.
    void writeIndex(const QUrl &folder, const QString &name, const QByteArray &text);
    [[nodiscard]] Entry *entryOf(const sdk::DocumentRef *document);
    [[nodiscard]] const Entry *activeEntry() const;

    Git m_git;
    // Edits settle before a diff.
    QTimer m_diffTimer;
    std::vector<Entry> m_entries;
    QList<QPointer<sdk::DocumentRef>> m_pending;
    QPointer<QObject> m_tip;
    quint64 m_enabled{1U};
};

} // namespace kode::plugins::git
