#include "Changes.h"

#include "Decorations.h"
#include "Events.h"

#include <Kode/Sdk/Diff.h>
#include <Kode/Sdk/DocumentRef.h>
#include <Kode/Sdk/Types.h>
#include <Kode/Sdk/ViewRef.h>
#include <Kode/Sdk/Workspace.h>

#include <QGuiApplication>
#include <QPointer>

#include <algorithm>

namespace kode::plugins::git
{

namespace
{

// As blame: larger documents are not followed.
constexpr qint64 mostLines{20'000};

[[nodiscard]] QUrl folderOf(const sdk::DocumentRef &document)
{
    return document.url().adjusted(QUrl::RemoveFilename);
}

// The repository's root, from the document's URL and its path from there.
[[nodiscard]] QUrl rootOf(const sdk::DocumentRef &document, const QString &path)
{
    QUrl root{document.url()};
    const QString full{root.path()};
    root.setPath(full.endsWith(u'/' + path) ? full.first(full.size() - path.size()) : folderOf(document).path());
    return root;
}

[[nodiscard]] QString joined(const QStringList &lines, qint64 first, qint64 count)
{
    return lines.sliced(first, count).join(QString{});
}

} // namespace

Changes::Changes(QObject *parent) : QObject{parent}
{
    constexpr qint32 settle{250};
    m_diffTimer.setSingleShot(true);
    m_diffTimer.setInterval(settle);
    connect(&m_diffTimer, &QTimer::timeout, this, &Changes::diffScheduled);
    connect(&Events::shared(), &Events::linesAsked, this, &Changes::linesAsked);
    sdk::Workspace const *const workspace{sdk::Workspace::shared()};
    if (workspace == nullptr) {
        return;
    }
    connect(workspace, &sdk::Workspace::activeDocumentChanged, this, [this, workspace] {
        follow(workspace->activeDocument());
    });
    connect(workspace, &sdk::Workspace::documentClosed, this, [this](const sdk::DocumentRef *document) {
        std::erase_if(m_entries, [document](const Entry &entry) {
            return entry.document == nullptr || entry.document == document;
        });
    });
    // The index may have changed meanwhile (git add in a terminal), or by the plugin.
    const auto reread{[this] {
        for (Entry &entry : m_entries) {
            if (entry.document != nullptr && (entry.flags & Entry::Reading) == 0U) {
                readBase(entry);
            }
        }
    }};
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [reread](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive) {
            reread();
        }
    });
    connect(&Events::shared(), &Events::indexChanged, this, reread);
    connect(&Events::shared(), &Events::headChanged, this, reread);
    follow(workspace->activeDocument());
}

void Changes::setEnabled(bool enabled)
{
    if (enabled == this->enabled()) {
        return;
    }
    m_enabled = enabled ? 1U : 0U;
    emit optionsChanged();
    for (const Entry &entry : m_entries) {
        show(entry);
    }
    if (sdk::Workspace const *const workspace{sdk::Workspace::shared()}; enabled && workspace != nullptr) {
        follow(workspace->activeDocument());
    }
}

void Changes::setTip(QObject *tip)
{
    if (tip == m_tip) {
        return;
    }
    m_tip = tip;
    emit optionsChanged();
    for (const Entry &entry : m_entries) {
        show(entry);
    }
}

void Changes::follow(sdk::DocumentRef *document)
{
    if (!enabled() || document == nullptr || document->url().isEmpty() || document->lineCount() > mostLines ||
        entryOf(document) != nullptr) {
        return;
    }
    if (document->loading()) {
        connect(
            document,
            &sdk::DocumentRef::stateChanged,
            this,
            [this, document = QPointer{document}] { follow(document); },
            Qt::SingleShotConnection
        );
        return;
    }
    connect(document, &sdk::DocumentRef::changed, this, [this, document = QPointer{document}] {
        if (document != nullptr && !m_pending.contains(document)) {
            m_pending.append(document);
        }
        m_diffTimer.start();
    });
    m_entries.push_back({.document = document, .path = {}, .base = {}, .hunks = {}});
    readBase(m_entries.back());
}

void Changes::readBase(Entry &entry)
{
    entry.flags |= Entry::Reading;
    const sdk::DocumentRef &document{*entry.document};
    const QUrl folder{folderOf(document)};
    m_git.run(
        folder,
        {QStringLiteral("ls-files"), QStringLiteral("--full-name"), QStringLiteral("--"), document.url().fileName()},
        {},
        [this, document = QPointer{entry.document}, folder](const Git::Result &listed) {
            Entry *const entry{entryOf(document)};
            if (entry == nullptr) {
                return;
            }
            const QString path{QString::fromUtf8(listed.output).section(u'\n', 0, 0)};
            // Not in the index (new, ignored), or not in a repository: nothing to compare.
            if (!listed.ok() || path.isEmpty()) {
                entry->flags = Entry::Known;
                entry->hunks.clear();
                show(*entry);
                return;
            }
            entry->path = path;
            m_git.run(
                folder,
                {QStringLiteral("show"), QStringLiteral(":./") + document->url().fileName()},
                {},
                [this, document](const Git::Result &shown) {
                    Entry *const entry{entryOf(document)};
                    if (entry == nullptr) {
                        return;
                    }
                    entry->flags = Entry::Known | (shown.ok() ? Entry::Tracked : 0U);
                    entry->base = QString::fromUtf8(shown.output);
                    // Kode's lines end in '\n' alone.
                    entry->base.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
                    diff(document);
                }
            );
        }
    );
}

void Changes::diffScheduled()
{
    for (const QPointer<sdk::DocumentRef> &document : std::exchange(m_pending, {})) {
        diff(document);
    }
}

void Changes::diff(const sdk::DocumentRef *document)
{
    Entry const *const entry{entryOf(document)};
    if (entry == nullptr || (entry->flags & Entry::Tracked) == 0U) {
        return;
    }
    const qint64 version{document->version()};
    sdk::Diff::lines(
        entry->base,
        document->text(),
        this,
        [this, document = QPointer{document}, version](const QList<sdk::LineChange> &changes) {
            Entry *const entry{entryOf(document)};
            // Edited meanwhile: the next diff is on its way.
            if (entry == nullptr || document->version() != version) {
                return;
            }
            entry->hunks.clear();
            std::ranges::transform(changes, std::back_inserter(entry->hunks), [](const sdk::LineChange &change) {
                return Hunk{
                    .before = change.before,
                    .beforeCount = change.beforeCount,
                    .after = change.after,
                    .afterCount = change.afterCount,
                };
            });
            show(*entry);
        }
    );
}

void Changes::show(const Entry &entry) const
{
    if (entry.document == nullptr) {
        return;
    }
    QList<sdk::LineMark> marks;
    if (enabled()) {
        for (const Mark &mark : marksOf(entry.hunks, entry.document->lineCount())) {
            marks.append({.line = mark.line, .count = mark.count, .kind = mark.kind});
        }
    }
    Decorations::shared().setMarks(entry.document, Decorations::Source::Changes, marks, m_tip);
}

QVariantMap Changes::changeAt(qint64 line) const
{
    const Entry *const entry{activeEntry()};
    if (entry == nullptr) {
        return {};
    }
    const qint64 lineCount{entry->document->lineCount()};
    const qsizetype index{hunkAt(entry->hunks, line, lineCount)};
    if (index < 0) {
        return {};
    }
    const Hunk &hunk{entry->hunks.at(index)};
    const QString kind{
        hunk.afterCount == 0 ? QStringLiteral("removed")
                             : (hunk.beforeCount == 0 ? QStringLiteral("added") : QStringLiteral("changed"))
    };
    return {
        {QStringLiteral("first"), markedLine(hunk, lineCount)},
        {QStringLiteral("count"), hunk.afterCount},
        {QStringLiteral("removed"), joined(linesOf(entry->base), hunk.before, hunk.beforeCount)},
        {QStringLiteral("kind"), kind},
        {QStringLiteral("index"), index + 1},
        {QStringLiteral("total"), entry->hunks.size()},
    };
}

bool Changes::revert(qint64 line)
{
    const Entry *const entry{activeEntry()};
    if (entry == nullptr) {
        return false;
    }
    sdk::DocumentRef &document{*entry->document};
    const qint64 lineCount{document.lineCount()};
    const qsizetype index{hunkAt(entry->hunks, line, lineCount)};
    if (index < 0) {
        return false;
    }
    const Hunk &hunk{entry->hunks.at(index)};
    const auto positionOf{[&document, lineCount](qint64 at) {
        return at < lineCount ? document.lineStart(at) : document.length();
    }};
    const qint64 start{positionOf(hunk.after)};
    const qint64 end{positionOf(hunk.after + hunk.afterCount)};
    QString text{joined(linesOf(entry->base), hunk.before, hunk.beforeCount)};
    // Back after a last line without its '\n'.
    if (start == document.length() && start > 0 && document.textRange(start - 1, 1) != QStringLiteral("\n")) {
        text.prepend(u'\n');
        if (text.endsWith(u'\n')) {
            text.chop(1);
        }
    }
    return document.applyEdits({{.position = start, .count = end - start, .text = text}}, document.version());
}

void Changes::stage(qint64 line)
{
    const Entry *const entry{activeEntry()};
    if (entry == nullptr) {
        return;
    }
    const sdk::DocumentRef &document{*entry->document};
    const qsizetype index{hunkAt(entry->hunks, line, document.lineCount())};
    if (index < 0) {
        return;
    }
    const QByteArray patch{patchOf(entry->path, entry->hunks.at(index), linesOf(entry->base), linesOf(document.text()))
    };
    // From the root: the patch's paths are the root's.
    m_git.run(
        rootOf(document, entry->path),
        {QStringLiteral("apply"), QStringLiteral("--cached"), QStringLiteral("--whitespace=nowarn"), QStringLiteral("-")
        },
        patch,
        [this, line](const Git::Result &applied) {
            // Either way the index is read again: refused, it was not as read.
            emit Events::shared().indexChanged();
            if (!applied.ok()) {
                emit failed(applied.error);
                return;
            }
            emit staged(line);
        }
    );
}

QWindow *Changes::focusWindow() const
{
    return QGuiApplication::focusWindow();
}

void Changes::compareWith(const QString &revision)
{
    sdk::Workspace *const workspace{sdk::Workspace::shared()};
    const sdk::DocumentRef *const document{workspace != nullptr ? workspace->activeDocument() : nullptr};
    if (document == nullptr || document->url().isEmpty()) {
        return;
    }
    const QUrl file{document->url()};
    const QString text{document->text()};
    const QString ref{revision.trimmed()};
    // Not an option of git's.
    if (ref.startsWith(u'-')) {
        emit failed(tr("“%1” is not a revision.").arg(ref));
        return;
    }
    const QString base{ref.isEmpty() ? tr("Index") : ref};
    // "./": the path from the folder git runs in.
    const QString blob{ref + QStringLiteral(":./") + file.fileName()};
    const QPointer<sdk::Workspace> shown{workspace};
    m_git.run(
        folderOf(*document),
        {QStringLiteral("cat-file"), QStringLiteral("blob"), blob},
        {},
        [this, file, text, base, shown](const Git::Result &result) {
            if (!result.ok()) {
                emit failed(tr("“%1” is not in %2.").arg(file.fileName(), base));
                return;
            }
            if (shown != nullptr) {
                shown->compare(file, QString::fromUtf8(result.output), text, {base, tr("Working Tree")});
            }
        }
    );
}

void Changes::lineHistory()
{
    const sdk::Workspace *const workspace{sdk::Workspace::shared()};
    const sdk::ViewRef *const view{workspace != nullptr ? workspace->activeView() : nullptr};
    const sdk::DocumentRef *const document{view != nullptr ? view->document() : nullptr};
    if (document == nullptr || document->url().isEmpty()) {
        return;
    }
    const qint64 start{std::min(view->selectionStart(), view->selectionEnd())};
    const qint64 end{std::max(view->selectionStart(), view->selectionEnd())};
    const qint64 first{document->lineAt(start)};
    qint64 last{document->lineAt(end)};
    // A selection of whole lines ends at the next one's start.
    if (last > first && document->lineStart(last) == end) {
        --last;
    }
    Events::shared().askLines(document->url(), static_cast<qint32>(first + 1), static_cast<qint32>(last + 1));
}

void Changes::stageFile()
{
    sdk::Workspace const *const workspace{sdk::Workspace::shared()};
    const sdk::DocumentRef *const document{workspace != nullptr ? workspace->activeDocument() : nullptr};
    if (document == nullptr || document->url().isEmpty()) {
        return;
    }
    writeIndex(folderOf(*document), document->url().fileName(), document->text().toUtf8());
}

void Changes::stageSelection()
{
    const sdk::Workspace *const workspace{sdk::Workspace::shared()};
    const sdk::ViewRef *const view{workspace != nullptr ? workspace->activeView() : nullptr};
    const sdk::DocumentRef *const document{view != nullptr ? view->document() : nullptr};
    const Entry *const entry{entryOf(document)};
    if (entry == nullptr || (entry->flags & Entry::Tracked) == 0U) {
        emit failed(tr("The file is not in the index: stage the whole file."));
        return;
    }
    const qint64 start{std::min(view->selectionStart(), view->selectionEnd())};
    const qint64 end{std::max(view->selectionStart(), view->selectionEnd())};
    const qint64 first{document->lineAt(start)};
    qint64 last{document->lineAt(end)};
    if (last > first && document->lineStart(last) == end) {
        --last;
    }
    const QString text{stagedText(linesOf(entry->base), linesOf(document->text()), entry->hunks, first, last)};
    if (text == entry->base) {
        emit failed(tr("No change on the selected lines."));
        return;
    }
    writeIndex(folderOf(*document), document->url().fileName(), text.toUtf8());
}

void Changes::writeIndex(const QUrl &folder, const QString &name, const QByteArray &text)
{
    const auto fail{[this](const Git::Result &result) {
        emit failed(result.error.isEmpty() ? QString::fromUtf8(result.output).trimmed() : result.error.trimmed());
    }};
    // Its mode in the index (an executable stays one), else a plain file's.
    m_git.run(
        folder,
        {QStringLiteral("ls-files"), QStringLiteral("--stage"), QStringLiteral("--"), name},
        {},
        [this, folder, name, text, fail](const Git::Result &listed) {
            if (!listed.ok()) {
                fail(listed);
                return;
            }
            const QString staged{QString::fromUtf8(listed.output).section(u' ', 0, 0)};
            const QString mode{staged.isEmpty() ? QStringLiteral("100644") : staged};
            // --path: the file's filters (line endings) apply.
            m_git.run(
                folder,
                {QStringLiteral("hash-object"),
                 QStringLiteral("-w"),
                 QStringLiteral("--stdin"),
                 QStringLiteral("--path=") + name},
                text,
                [this, folder, name, mode, fail](const Git::Result &hashed) {
                    if (!hashed.ok()) {
                        fail(hashed);
                        return;
                    }
                    const QString object{QString::fromUtf8(hashed.output).trimmed()};
                    m_git.run(
                        folder,
                        {QStringLiteral("update-index"),
                         QStringLiteral("--add"),
                         QStringLiteral("--cacheinfo"),
                         mode + u',' + object + u',' + name},
                        {},
                        [fail](const Git::Result &updated) {
                            emit Events::shared().indexChanged();
                            if (!updated.ok()) {
                                fail(updated);
                            }
                        }
                    );
                }
            );
        }
    );
}

qint64 Changes::changeLine(qint64 line, qint32 step) const
{
    const Entry *const entry{activeEntry()};
    if (entry == nullptr || entry->hunks.isEmpty()) {
        return -1;
    }
    const qint64 lineCount{entry->document->lineCount()};
    const qsizetype at{hunkAt(entry->hunks, line, lineCount)};
    const qsizetype count{entry->hunks.size()};
    const qsizetype index{(((std::max<qsizetype>(at, 0) + step) % count) + count) % count};
    return markedLine(entry->hunks.at(index), lineCount);
}

void Changes::goTo(qint64 line) const
{
    const sdk::Workspace *const workspace{sdk::Workspace::shared()};
    sdk::ViewRef *const view{workspace != nullptr ? workspace->activeView() : nullptr};
    sdk::DocumentRef const *const document{view != nullptr ? view->document() : nullptr};
    if (document == nullptr || line < 0 || line >= document->lineCount()) {
        return;
    }
    const qint64 position{document->lineStart(line)};
    view->select(position, position);
}

Changes::Entry *Changes::entryOf(const sdk::DocumentRef *document)
{
    const auto found{std::ranges::find_if(m_entries, [document](const Entry &entry) {
        return document != nullptr && entry.document == document;
    })};
    return found == m_entries.end() ? nullptr : &*found;
}

const Changes::Entry *Changes::activeEntry() const
{
    sdk::Workspace const *const workspace{sdk::Workspace::shared()};
    const sdk::DocumentRef *const document{workspace != nullptr ? workspace->activeDocument() : nullptr};
    const auto found{std::ranges::find_if(m_entries, [document](const Entry &entry) {
        return document != nullptr && entry.document == document;
    })};
    return found == m_entries.end() ? nullptr : &*found;
}

} // namespace kode::plugins::git
