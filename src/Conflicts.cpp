#include "Conflicts.h"

#include "Decorations.h"
#include "Events.h"
#include "MergeEditor.h"
#include "Options.h"

#include <Kode/Sdk/DocumentRef.h>
#include <Kode/Sdk/Types.h>
#include <Kode/Sdk/ViewRef.h>
#include <Kode/Sdk/Workspace.h>

#include <algorithm>
#include <iterator>
#include <ranges>

namespace kode::plugins::git
{

namespace
{

// "#aarrggbb": current green, incoming blue (as VS Code's), markers and base grey.
const QString markerColor{QStringLiteral("#38808080")};
const QString currentColor{QStringLiteral("#3036b45a")};
const QString baseColor{QStringLiteral("#20a0a0a0")};
const QString incomingColor{QStringLiteral("#303b82f6")};

// Larger documents are not scanned on each edit.
constexpr qint64 mostLength{qint64{8} * 1024 * 1024};

// Each block in the gutter and the minimap, its markers included.
[[nodiscard]] QList<sdk::LineMark> marksOf(const QList<Conflict> &conflicts)
{
    QList<sdk::LineMark> marks;
    marks.reserve(conflicts.size());
    std::ranges::transform(conflicts, std::back_inserter(marks), [](const Conflict &conflict) {
        return sdk::LineMark{
            .line = conflict.start,
            .count = conflict.end - conflict.start + 1,
            .kind = sdk::LineMark::Conflict
        };
    });
    return marks;
}

[[nodiscard]] QList<sdk::LineBand> bandsOf(const QList<Conflict> &conflicts)
{
    QList<sdk::LineBand> bands;
    bands.reserve(conflicts.size() * 6);
    for (const Conflict &conflict : conflicts) {
        const qint64 currentEnd{conflict.base >= 0 ? conflict.base : conflict.separator};
        bands.append({.line = conflict.start, .count = 1, .color = markerColor});
        bands.append({.line = conflict.start + 1, .count = currentEnd - conflict.start - 1, .color = currentColor});
        if (conflict.base >= 0) {
            bands.append({.line = conflict.base, .count = 1, .color = markerColor});
            bands.append(
                {.line = conflict.base + 1, .count = conflict.separator - conflict.base - 1, .color = baseColor}
            );
        }
        bands.append({.line = conflict.separator, .count = 1, .color = markerColor});
        bands.append(
            {.line = conflict.separator + 1, .count = conflict.end - conflict.separator - 1, .color = incomingColor}
        );
        bands.append({.line = conflict.end, .count = 1, .color = markerColor});
    }
    bands.removeIf([](const sdk::LineBand &band) { return band.count <= 0; });
    return bands;
}

const QString currentKey{QStringLiteral("current")};
const QString incomingKey{QStringLiteral("incoming")};
const QString bothKey{QStringLiteral("both")};
const QString mergeKey{QStringLiteral("merge")};
const QString compareKey{QStringLiteral("compare")};
const QString resolvedKey{QStringLiteral("resolved")};
// Their buttons in the bands' hues.
const QString currentButton{QStringLiteral("#36b45a")};
const QString incomingButton{QStringLiteral("#3b82f6")};

[[nodiscard]] QList<sdk::LineAction> actionsOf(const QList<Conflict> &conflicts)
{
    QList<sdk::LineAction> actions;
    actions.reserve(conflicts.size() * 4);
    for (const Conflict &conflict : conflicts) {
        actions.append(
            {.key = currentKey,
             .text = Conflicts::tr("Accept Current Change"),
             .color = currentButton,
             .line = conflict.start}
        );
        actions.append(
            {.key = incomingKey,
             .text = Conflicts::tr("Accept Incoming Change"),
             .color = incomingButton,
             .line = conflict.start}
        );
        actions.append({.key = bothKey, .text = Conflicts::tr("Accept Both Changes"), .line = conflict.start});
        actions.append({.key = compareKey, .text = Conflicts::tr("Compare Changes"), .line = conflict.start});
        actions.append({.key = mergeKey, .text = Conflicts::tr("Merge Editor"), .line = conflict.start});
    }
    return actions;
}

[[nodiscard]] QUrl folderOf(const QUrl &file)
{
    return file.adjusted(QUrl::RemoveFilename);
}

[[nodiscard]] sdk::ViewRef *activeView()
{
    const sdk::Workspace *const workspace{sdk::Workspace::shared()};
    return workspace != nullptr ? workspace->activeView() : nullptr;
}

} // namespace

Conflicts::Conflicts(QObject *parent) : QObject{parent}
{
    connect(&Options::shared(), &Options::changed, this, [this] { scan(true); });
    constexpr qint32 settle{150};
    m_scanTimer.setSingleShot(true);
    m_scanTimer.setInterval(settle);
    connect(&m_scanTimer, &QTimer::timeout, this, [this] { scan(); });
    sdk::Workspace const *const workspace{sdk::Workspace::shared()};
    if (workspace == nullptr) {
        return;
    }
    connect(workspace, &sdk::Workspace::activeDocumentChanged, this, [this, workspace] {
        follow(workspace->activeDocument());
    });
    connect(workspace, &sdk::Workspace::activeViewChanged, this, &Conflicts::followView);
    follow(workspace->activeDocument());
    followView();
}

void Conflicts::follow(sdk::DocumentRef *document)
{
    if (document == m_document) {
        return;
    }
    disconnect(m_changed);
    disconnect(m_state);
    m_document = document;
    m_conflicts.clear();
    m_resolvable &= AtConflict;
    emit countChanged();
    if (document == nullptr) {
        return;
    }
    // Loading, then each edit: scanned once they settle.
    m_changed = connect(document, &sdk::DocumentRef::changed, &m_scanTimer, qOverload<>(&QTimer::start));
    m_state = connect(document, &sdk::DocumentRef::stateChanged, &m_scanTimer, qOverload<>(&QTimer::start));
    scan(true);
}

void Conflicts::followView()
{
    disconnect(m_selection);
    if (sdk::ViewRef const *const view{activeView()}) {
        m_selection = connect(view, &sdk::ViewRef::selectionChanged, this, &Conflicts::updateAt);
    }
    updateAt();
}

void Conflicts::updateAt()
{
    sdk::ViewRef const *const view{activeView()};
    const qint64 caret{view != nullptr && view->document() == m_document ? view->cursorPosition() : -1};
    const bool at{caret >= 0 && std::ranges::any_of(m_conflicts, [caret](const Conflict &conflict) {
                      return caret >= conflict.startAt && caret < std::max(conflict.after, conflict.endAt + 1);
                  })};
    if (at == atConflict()) {
        return;
    }
    m_resolvable = at ? (m_resolvable | AtConflict) : (m_resolvable & ~AtConflict);
    emit atConflictChanged();
}

void Conflicts::scan(bool force)
{
    sdk::DocumentRef *const document{m_document};
    if (document == nullptr || document->loading() || document->length() > mostLength) {
        return;
    }
    const QString text{document->text()};
    QList<Conflict> conflicts{conflictsIn(text)};
    if (conflicts.isEmpty() && m_conflicts.isEmpty() && !force) {
        // Loaded since it was followed: whether git waits for it, once.
        if ((m_resolvable & Checked) == 0U) {
            checkUnmerged();
        }
        return;
    }
    const bool resolvedNow{!m_conflicts.isEmpty() && conflicts.isEmpty()};
    if (!conflicts.isEmpty()) {
        m_seen.insert(document->url());
    }
    m_conflicts = std::move(conflicts);
    Decorations::shared().setBands(document, Decorations::Source::Conflicts, bandsOf(m_conflicts));
    Decorations::shared().setMarks(document, Decorations::Source::Conflicts, marksOf(m_conflicts));
    decorate(document);
    emit countChanged();
    updateAt();
    // The last block gone, or a document followed again: whether git waits for it.
    if (resolvedNow || (force && m_conflicts.isEmpty())) {
        checkUnmerged();
    }
}

void Conflicts::decorate(sdk::DocumentRef *document) const
{
    QList<sdk::LineAction> actions{
        Options::shared().conflictActions() ? actionsOf(m_conflicts) : QList<sdk::LineAction>{}
    };
    if (m_conflicts.isEmpty() && (m_resolvable & Resolvable) != 0U) {
        actions.append({.key = resolvedKey, .text = tr("Mark as Resolved"), .color = currentButton, .line = 0});
    }
    document->setActions(actions);
    connect(document, &sdk::DocumentRef::actionTriggered, this, &Conflicts::triggered, Qt::UniqueConnection);
}

void Conflicts::checkUnmerged()
{
    sdk::DocumentRef *const document{m_document};
    // Only a file seen with conflicts: no git run for every document shown.
    if (document == nullptr || document->loading() || !m_seen.contains(document->url())) {
        return;
    }
    m_resolvable |= Checked;
    m_git.run(
        folderOf(document->url()),
        {QStringLiteral("ls-files"), QStringLiteral("--unmerged"), QStringLiteral("--"), document->url().fileName()},
        {},
        [this, document = QPointer{document}](const Git::Result &result) {
            if (document == nullptr || document != m_document) {
                return;
            }
            // "<mode> <object> <stage>\t<path>": both sides there (not one side's deletion: Keep or Delete).
            const QString listed{QString::fromUtf8(result.output)};
            const bool both{listed.contains(QStringLiteral(" 2\t")) && listed.contains(QStringLiteral(" 3\t"))};
            const quint32 resolvable{result.ok() && both && m_conflicts.isEmpty() ? Resolvable : 0U};
            if (resolvable == (m_resolvable & Resolvable)) {
                return;
            }
            m_resolvable = (m_resolvable & AtConflict) | Checked | resolvable;
            decorate(document);
        }
    );
}

void Conflicts::markResolved(sdk::DocumentRef *document)
{
    if (!document->modified()) {
        stageResolved(document->url());
        return;
    }
    const QUrl file{document->url()};
    connect(document, &sdk::DocumentRef::saved, this, [this, file] { stageResolved(file); }, Qt::SingleShotConnection);
    document->save();
}

void Conflicts::stageResolved(const QUrl &file)
{
    m_git.run(
        folderOf(file),
        {QStringLiteral("add"), QStringLiteral("--"), file.fileName()},
        {},
        [this, file](const Git::Result &result) {
            emit Events::shared().indexChanged();
            emit Events::shared().headChanged();
            if (result.ok()) {
                m_seen.remove(file);
                m_resolvable &= ~Resolvable;
                if (m_document != nullptr) {
                    decorate(m_document);
                }
            }
        }
    );
}

void Conflicts::acceptCurrent()
{
    accept(ConflictSide::Current);
}

void Conflicts::acceptIncoming()
{
    accept(ConflictSide::Incoming);
}

void Conflicts::acceptBoth()
{
    accept(ConflictSide::Both);
}

void Conflicts::accept(ConflictSide side)
{
    sdk::ViewRef *const view{activeView()};
    sdk::DocumentRef *const document{view != nullptr ? view->document() : nullptr};
    if (document == nullptr || document != m_document) {
        return;
    }
    scan();
    const qint64 caret{view->cursorPosition()};
    const auto found{std::ranges::find_if(m_conflicts, [caret](const Conflict &conflict) {
        return caret >= conflict.startAt && caret < std::max(conflict.after, conflict.endAt + 1);
    })};
    if (found == m_conflicts.end()) {
        return;
    }
    const Resolution resolution{resolve(document->text(), *found, side)};
    const qint64 caretAfter{resolution.position};
    view->edit(
        {{.position = resolution.position, .count = resolution.count, .text = resolution.text}},
        caretAfter,
        caretAfter
    );
    scan();
}

void Conflicts::acceptAllCurrent()
{
    acceptAll(ConflictSide::Current);
}

void Conflicts::acceptAllIncoming()
{
    acceptAll(ConflictSide::Incoming);
}

void Conflicts::acceptAllBoth()
{
    acceptAll(ConflictSide::Both);
}

void Conflicts::acceptAll(ConflictSide side)
{
    sdk::DocumentRef *const document{m_document};
    if (document == nullptr) {
        return;
    }
    const QString text{document->text()};
    QList<sdk::Edit> edits;
    for (const Conflict &conflict : conflictsIn(text)) {
        const Resolution resolution{resolve(text, conflict, side)};
        edits.append({.position = resolution.position, .count = resolution.count, .text = resolution.text});
    }
    if (!edits.isEmpty()) {
        document->applyEdits(edits, document->version());
    }
}

void Conflicts::triggered(qint64 line, const QString &key)
{
    // Any document with links, active or not.
    auto *const document{qobject_cast<sdk::DocumentRef *>(sender())};
    if (document == nullptr) {
        return;
    }
    if (key == mergeKey) {
        MergeEditor::shared().resolve(document->url());
        return;
    }
    if (key == resolvedKey) {
        markResolved(document);
        return;
    }
    const QString text{document->text()};
    const QList<Conflict> conflicts{conflictsIn(text)};
    const auto found{std::ranges::find(conflicts, line, &Conflict::start)};
    if (found == conflicts.end()) {
        return;
    }
    if (key == compareKey) {
        const ConflictSides sides{sidesOf(text, *found)};
        if (sdk::Workspace *const workspace{sdk::Workspace::shared()}) {
            workspace->compare(document->url(), sides.current, sides.incoming, {tr("Current"), tr("Incoming")});
        }
        return;
    }
    const ConflictSide side{
        key == currentKey ? ConflictSide::Current : (key == incomingKey ? ConflictSide::Incoming : ConflictSide::Both)
    };
    const Resolution resolution{resolve(text, *found, side)};
    document->applyEdits(
        {{.position = resolution.position, .count = resolution.count, .text = resolution.text}},
        document->version()
    );
}

void Conflicts::next()
{
    go(true);
}

void Conflicts::previous()
{
    go(false);
}

void Conflicts::go(bool forward)
{
    sdk::ViewRef *const view{activeView()};
    if (view == nullptr || view->document() != m_document) {
        return;
    }
    scan();
    if (m_conflicts.isEmpty()) {
        return;
    }
    const qint64 caret{view->cursorPosition()};
    const Conflict *target{nullptr};
    if (forward) {
        const auto after{std::ranges::find_if(m_conflicts, [caret](const Conflict &conflict) {
            return conflict.startAt > caret;
        })};
        // Round the end, as Next Change.
        target = after != m_conflicts.end() ? &*after : &m_conflicts.front();
    } else {
        const auto before{std::ranges::find_if(m_conflicts | std::views::reverse, [caret](const Conflict &conflict) {
            return conflict.startAt < caret;
        })};
        target = before != std::ranges::rend(m_conflicts) ? &*before : &m_conflicts.back();
    }
    view->select(target->startAt, target->startAt);
    view->focus();
}

} // namespace kode::plugins::git
