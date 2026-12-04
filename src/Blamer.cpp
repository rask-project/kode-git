#include "Blamer.h"

#include "Options.h"

#include "Events.h"

#include <Kode/Sdk/DocumentRef.h>
#include <Kode/Sdk/Types.h>
#include <Kode/Sdk/ViewRef.h>
#include <Kode/Sdk/Workspace.h>

#include "Decorations.h"

#include <QClipboard>
#include <QDateTime>
#include <QGuiApplication>

#include <algorithm>

namespace kode::plugins::git
{

namespace
{

// Larger documents are blamed a line at a time: git takes long, and the column would be huge.
constexpr qint64 mostLines{20'000};
constexpr qint64 millisecondsPerSecond{1000};
// A selected commit's lines.
const QString selectedColor{QStringLiteral("#2a0a84ff")};
// The column's names, in characters.
constexpr qsizetype nameLength{14};
constexpr qsizetype hashLength{40};

[[nodiscard]] QUrl folderOf(const sdk::DocumentRef &document)
{
    return document.url().adjusted(QUrl::RemoveFilename);
}

} // namespace

Blamer::Blamer(QObject *parent) : QObject{parent}
{
    constexpr qint32 rest{300};
    m_caretTimer.setSingleShot(true);
    m_caretTimer.setInterval(rest);
    connect(&m_caretTimer, &QTimer::timeout, this, &Blamer::blameCaretLine);
    connect(&Options::shared(), &Options::changed, this, [this] {
        for (const Entry &entry : m_entries) {
            show(entry);
        }
    });
    sdk::Workspace const *const workspace{sdk::Workspace::shared()};
    if (workspace == nullptr) {
        return;
    }
    connect(workspace, &sdk::Workspace::activeDocumentChanged, this, [this, workspace] {
        blame(workspace->activeDocument());
    });
    connect(workspace, &sdk::Workspace::documentSaved, this, [this](sdk::DocumentRef *document) {
        entryOf(document).flags &= ~Entry::Done;
        blame(document);
    });
    connect(workspace, &sdk::Workspace::documentClosed, this, [this](sdk::DocumentRef *document) {
        std::erase_if(m_entries, [document](const Entry &entry) {
            return entry.document == nullptr || entry.document == document;
        });
    });
    // Back to the front: HEAD may have moved meanwhile (a commit, a checkout).
    const auto again{[this, workspace] {
        for (Entry &entry : m_entries) {
            entry.flags &= ~Entry::Done;
        }
        blame(workspace->activeDocument());
    }};
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [again](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive) {
            again();
        }
    });
    connect(&Events::shared(), &Events::headChanged, this, again);
    connect(workspace, &sdk::Workspace::activeViewChanged, this, &Blamer::followView);
    followView();
    blame(workspace->activeDocument());
}

void Blamer::followView()
{
    disconnect(m_viewSelection);
    disconnect(m_viewEscape);
    sdk::Workspace const *const workspace{sdk::Workspace::shared()};
    sdk::ViewRef const *const view{workspace != nullptr ? workspace->activeView() : nullptr};
    if (view != nullptr) {
        m_viewSelection = connect(view, &sdk::ViewRef::selectionChanged, &m_caretTimer, qOverload<>(&QTimer::start));
        m_viewEscape = connect(view, &sdk::ViewRef::escapePressed, this, &Blamer::hideFileBlame);
    }
}

void Blamer::hideFileBlame()
{
    sdk::Workspace const *const workspace{sdk::Workspace::shared()};
    sdk::DocumentRef const *const document{workspace != nullptr ? workspace->activeDocument() : nullptr};
    if (document != nullptr && document->labelColumn()) {
        toggleFileBlame();
    }
}

void Blamer::blameCaretLine()
{
    sdk::Workspace const *const workspace{sdk::Workspace::shared()};
    sdk::ViewRef const *const view{workspace != nullptr ? workspace->activeView() : nullptr};
    sdk::DocumentRef *const document{view != nullptr ? view->document() : nullptr};
    if (document == nullptr || document->lineCount() <= mostLines || document->loading()) {
        return;
    }
    Entry &entry{entryOf(document)};
    const qint64 line{document->lineAt(view->cursorPosition())};
    if ((entry.flags & Entry::Running) != 0U || (line == entry.line && (entry.flags & Entry::Done) != 0U)) {
        return;
    }
    entry.line = line;
    entry.flags &= ~Entry::Done;
    blame(document);
}

QUrl Blamer::rootOf(const QUrl &folder) const
{
    const QString root{m_repositories.value(folder).root};
    if (root.isEmpty()) {
        return folder;
    }
    QUrl url{folder};
    url.setPath(root + u'/');
    return url;
}

QStringList Blamer::blameArguments(const Repository &repository) const
{
    QStringList arguments{QStringLiteral("blame"), QStringLiteral("--porcelain")};
    if (ignoreWhitespace()) {
        arguments.append(QStringLiteral("-w"));
    }
    if (!repository.ignoreRevs.isEmpty()) {
        arguments.append({QStringLiteral("--ignore-revs-file"), repository.ignoreRevs});
    }
    return arguments;
}

void Blamer::copy(const QString &text) const
{
    QGuiApplication::clipboard()->setText(text);
}

void Blamer::setLineBlame(bool shown)
{
    if (shown == lineBlame()) {
        return;
    }
    m_flags = shown ? (m_flags | LineBlame) : (m_flags & ~LineBlame);
    emit optionsChanged();
    for (const Entry &entry : m_entries) {
        show(entry);
    }
}

void Blamer::setIgnoreWhitespace(bool ignore)
{
    if (ignore == ignoreWhitespace()) {
        return;
    }
    m_flags = ignore ? (m_flags | IgnoreWhitespace) : (m_flags & ~IgnoreWhitespace);
    emit optionsChanged();
    for (Entry &entry : m_entries) {
        entry.flags &= ~Entry::Done;
    }
    if (sdk::Workspace const *const workspace{sdk::Workspace::shared()}) {
        blame(workspace->activeDocument());
    }
}

void Blamer::setTip(QObject *tip)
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

void Blamer::toggleFileBlame()
{
    sdk::Workspace const *const workspace{sdk::Workspace::shared()};
    sdk::DocumentRef *const document{workspace != nullptr ? workspace->activeDocument() : nullptr};
    if (document == nullptr) {
        return;
    }
    document->setLabelColumn(!document->labelColumn());
    blame(document);
}

QVariantMap Blamer::commit(const QString &hash, qint32 line) const
{
    const Entry *const entry{activeEntry()};
    if (entry == nullptr) {
        return {};
    }
    const auto found{std::ranges::find(entry->blame.commits, hash, &Commit::hash)};
    if (found == entry->blame.commits.end()) {
        return {};
    }
    const qint64 index{std::ranges::distance(entry->blame.commits.begin(), found)};
    const auto run{std::ranges::find_if(entry->blame.runs, [index, line](const BlameRun &each) {
        return each.commit == index && line >= each.line && line < each.line + each.count;
    })};
    return {
        {QStringLiteral("hash"), found->hash},
        {QStringLiteral("author"), found->author},
        {QStringLiteral("email"), found->email},
        {QStringLiteral("time"), found->time * millisecondsPerSecond},
        {QStringLiteral("summary"), found->summary},
        {QStringLiteral("uncommitted"), found->uncommitted()},
        {QStringLiteral("path"), found->path},
        {QStringLiteral("origin"), run != entry->blame.runs.end() ? run->origin + (line - run->line) : -1},
    };
}

void Blamer::requestPrevious(const QString &hash, const QString &path, qint32 origin)
{
    const Entry *const entry{activeEntry()};
    if (entry == nullptr || entry->document == nullptr || path.isEmpty() || origin < 0) {
        emit previousFound(hash, {});
        return;
    }
    const QUrl folder{folderOf(*entry->document)};
    QStringList arguments{blameArguments(m_repositories.value(folder))};
    arguments.append({QStringLiteral("-L%1,%1").arg(origin + 1), hash + QStringLiteral("^"), QStringLiteral("--"), path}
    );
    m_git.run(rootOf(folder), arguments, {}, [this, hash](const Git::Result &result) {
        const std::optional<Blame> blame{result.ok() ? parseBlame(result.output) : std::nullopt};
        // The commit added the line: nothing before it.
        if (!blame || blame->commits.isEmpty() || blame->runs.isEmpty()) {
            emit previousFound(hash, {});
            return;
        }
        const Commit &before{blame->commits.front()};
        emit previousFound(
            hash,
            {
                {QStringLiteral("hash"), before.hash},
                {QStringLiteral("author"), before.author},
                {QStringLiteral("email"), before.email},
                {QStringLiteral("time"), before.time * millisecondsPerSecond},
                {QStringLiteral("summary"), before.summary},
                {QStringLiteral("uncommitted"), false},
                {QStringLiteral("path"), before.path},
                {QStringLiteral("origin"), blame->runs.front().origin},
            }
        );
    });
}

void Blamer::showCommit(const QString &hash)
{
    const Entry *const entry{activeEntry()};
    if (entry == nullptr || entry->document == nullptr) {
        return;
    }
    const QUrl root{rootOf(folderOf(*entry->document))};
    constexpr qsizetype shortHash{7};
    QUrl file{root};
    // Named for the highlighting (a patch) and by its commit.
    file.setPath(root.path() + QStringLiteral("commit-%1.diff").arg(hash.left(shortHash)));
    m_git.run(
        root,
        {QStringLiteral("show"), QStringLiteral("--stat"), QStringLiteral("--patch"), hash},
        {},
        [file, hash](const Git::Result &result) {
            sdk::Workspace *const workspace{sdk::Workspace::shared()};
            if (result.ok() && workspace != nullptr) {
                workspace->openText(file, QString::fromUtf8(result.output), tr("Commit %1").arg(hash.left(shortHash)));
            }
        }
    );
}

void Blamer::select(const QString &hash)
{
    sdk::Workspace const *const workspace{sdk::Workspace::shared()};
    sdk::DocumentRef *const document{workspace != nullptr ? workspace->activeDocument() : nullptr};
    const Entry *const entry{activeEntry()};
    if (document == nullptr) {
        return;
    }
    QList<sdk::LineBand> bands;
    if (entry != nullptr && !hash.isEmpty()) {
        const auto found{std::ranges::find(entry->blame.commits, hash, &Commit::hash)};
        const qint64 index{std::ranges::distance(entry->blame.commits.begin(), found)};
        for (const BlameRun &run : joinedRuns(entry->blame.runs)) {
            if (run.commit == index) {
                bands.append({.line = run.line, .count = run.count, .color = selectedColor});
            }
        }
    }
    Decorations::shared().setBands(document, Decorations::Source::Blame, bands);
}

void Blamer::lineHistory(qint32 line) const
{
    const sdk::Workspace *const workspace{sdk::Workspace::shared()};
    const sdk::DocumentRef *const document{workspace != nullptr ? workspace->activeDocument() : nullptr};
    if (document != nullptr && line >= 0) {
        Events::shared().askLines(document->url(), line + 1, line + 1);
    }
}

void Blamer::requestDetails(const QString &hash, const QString &path, qint32 origin)
{
    const Entry *const entry{activeEntry()};
    if (entry == nullptr || entry->document == nullptr) {
        return;
    }
    const QUrl folder{folderOf(*entry->document)};
    const QUrl root{rootOf(folder)};
    const QString remote{m_repositories.value(folder).remote};
    const QString link{commitLink(remote, hash)};
    const QString atLine{path.isEmpty() || origin < 0 ? QString{} : lineLink(remote, hash, path, origin)};
    m_git.run(
        root,
        {QStringLiteral("show"), QStringLiteral("-s"), QStringLiteral("--format=%B"), hash},
        {},
        [this, root, hash, path, origin, link, atLine](const Git::Result &shown) {
            const QString message{shown.ok() ? QString::fromUtf8(shown.output).trimmed() : QString{}};
            if (path.isEmpty() || origin < 0) {
                emit detailsFound(hash, message, link, atLine, {});
                return;
            }
            // What it changed there: its patch of the file, without context.
            m_git.run(
                root,
                {QStringLiteral("show"),
                 QStringLiteral("--format="),
                 QStringLiteral("-U0"),
                 QStringLiteral("--no-color"),
                 hash,
                 QStringLiteral("--"),
                 path},
                {},
                [this, hash, origin, message, link, atLine](const Git::Result &patch) {
                    emit detailsFound(
                        hash,
                        message,
                        link,
                        atLine,
                        patch.ok() ? hunkAround(patch.output, origin) : QString{}
                    );
                }
            );
        }
    );
}

Blamer::Entry &Blamer::entryOf(sdk::DocumentRef *document)
{
    const auto found{std::ranges::find_if(m_entries, [document](const Entry &entry) {
        return entry.document == document;
    })};
    if (found != m_entries.end()) {
        return *found;
    }
    m_entries.push_back({.document = document, .blame = {}});
    return m_entries.back();
}

const Blamer::Entry *Blamer::activeEntry() const
{
    sdk::Workspace const *const workspace{sdk::Workspace::shared()};
    sdk::DocumentRef *const document{workspace != nullptr ? workspace->activeDocument() : nullptr};
    const auto found{std::ranges::find_if(m_entries, [document](const Entry &entry) {
        return entry.document == document;
    })};
    return document != nullptr && found != m_entries.end() ? &*found : nullptr;
}

void Blamer::blame(sdk::DocumentRef *document)
{
    if (document == nullptr || document->url().isEmpty()) {
        return;
    }
    // Read later (always so on a host): blamed once it is.
    if (document->loading()) {
        connect(
            document,
            &sdk::DocumentRef::stateChanged,
            this,
            [this, document = QPointer{document}] { blame(document); },
            Qt::SingleShotConnection
        );
        return;
    }
    Entry &entry{entryOf(document)};
    if (document->lineCount() > mostLines) {
        entry.flags |= Entry::OneLine;
        // Its caret's line, once known.
        if (entry.line < 0) {
            m_caretTimer.start();
            return;
        }
    } else {
        entry.flags &= ~Entry::OneLine;
    }
    if ((entry.flags & (Entry::Done | Entry::Running)) != 0U) {
        return;
    }
    entry.flags |= Entry::Running;
    knowRepository(folderOf(*document), [this, document = QPointer{document}] {
        if (document != nullptr) {
            run(entryOf(document));
        }
    });
}

void Blamer::run(Entry &entry)
{
    sdk::DocumentRef &document{*entry.document};
    const QUrl folder{folderOf(document)};
    const Repository repository{m_repositories.value(folder)};
    if ((repository.flags & Repository::NotGit) != 0U) {
        entry.flags &= ~Entry::Running;
        entry.flags |= Entry::Done;
        return;
    }
    QStringList arguments{blameArguments(repository)};
    const bool oneLine{(entry.flags & Entry::OneLine) != 0U};
    if (oneLine) {
        arguments.append(QStringLiteral("-L%1,%1").arg(entry.line + 1));
    }
    // A large saved document is read by git itself, not copied for it.
    const bool contents{!oneLine || document.modified()};
    if (contents) {
        arguments.append({QStringLiteral("--contents"), QStringLiteral("-")});
    }
    arguments.append({QStringLiteral("--"), document.url().fileName()});
    const qint64 version{document.version()};
    m_git.run(
        folder,
        arguments,
        contents ? document.text().toUtf8() : QByteArray{},
        [this, document = QPointer{&document}, version](const Git::Result &result) {
            finished(document, version, result);
        }
    );
}

void Blamer::finished(const sdk::DocumentRef *document, qint64 version, const Git::Result &result)
{
    const auto found{std::ranges::find_if(m_entries, [document](const Entry &entry) {
        return entry.document == document;
    })};
    if (document == nullptr || found == m_entries.end()) {
        return;
    }
    Entry &entry{*found};
    entry.flags &= ~Entry::Running;
    // Edited meanwhile: the lines moved; the labels shown move with the edits until the next save.
    if (document->version() != version) {
        return;
    }
    entry.flags |= Entry::Done;
    // Not tracked (a new file), or no longer in a repository.
    const std::optional<Blame> blame{result.ok() ? parseBlame(result.output) : std::nullopt};
    entry.blame = blame.value_or(Blame{});
    show(entry);
    // The caret may have moved on meanwhile.
    if ((entry.flags & Entry::OneLine) != 0U) {
        m_caretTimer.start();
    }
}

void Blamer::show(const Entry &entry) const
{
    if (entry.document == nullptr) {
        return;
    }
    const Repository repository{m_repositories.value(folderOf(*entry.document))};
    const qint64 now{QDateTime::currentSecsSinceEpoch()};
    const QList<Commit> &commits{entry.blame.commits};
    if (commits.isEmpty()) {
        entry.document->setLabels({}, {}, -1, nullptr);
        return;
    }
    qint64 oldest{std::numeric_limits<qint64>::max()};
    qint64 newest{0};
    for (const Commit &commit : commits | std::views::filter([](const Commit &one) { return !one.uncommitted(); })) {
        oldest = std::min(oldest, commit.time);
        newest = std::max(newest, commit.time);
    }
    QList<sdk::LineLabel> labels;
    labels.reserve(commits.size() + 1);
    std::ranges::transform(commits, std::back_inserter(labels), [&](const Commit &commit) {
        return sdk::LineLabel{
            .key = commit.hash,
            .annotation = lineBlame() ? annotation(
                                            commit,
                                            repository.email,
                                            now,
                                            Options::shared().blameFormat(),
                                            Options::shared().absoluteDates()
                                        )
                                      : QString{},
            .column = columnText(commit, repository.email, nameLength),
            .color = commit.uncommitted() ? QString{} : ageColor(commit.time, oldest, newest),
        };
    });
    // What an edited line reads until the next blame.
    const auto edited{std::ranges::distance(commits.begin(), std::ranges::find_if(commits, &Commit::uncommitted))};
    if (edited == commits.size()) {
        const Commit uncommitted{.hash = QString{hashLength, u'0'}, .author = {}, .email = {}, .summary = {}};
        labels.append({
            .key = uncommitted.hash,
            .annotation = lineBlame() ? annotation(uncommitted, repository.email, now) : QString{},
            .column = columnText(uncommitted, repository.email, nameLength),
            .color = {},
        });
    }
    const QList<BlameRun> joined{joinedRuns(entry.blame.runs)};
    QList<sdk::LabelRun> runs;
    runs.reserve(joined.size());
    std::ranges::transform(joined, std::back_inserter(runs), [](const BlameRun &run) {
        return sdk::LabelRun{.line = run.line, .count = run.count, .label = run.commit};
    });
    entry.document->setLabels(labels, runs, edited, m_tip);
}

void Blamer::knowRepository(const QUrl &folder, std::function<void()> done)
{
    if ((m_repositories.value(folder).flags & Repository::Known) != 0U) {
        done();
        return;
    }
    std::vector<std::function<void()>> &waiting{m_waiting[folder]};
    waiting.push_back(std::move(done));
    if (waiting.size() > 1) {
        return;
    }
    const auto known{[this, folder](Repository repository) {
        repository.flags |= Repository::Known;
        m_repositories.insert(folder, repository);
        for (const std::function<void()> &waiter : m_waiting.take(folder)) {
            waiter();
        }
    }};
    m_git.run(
        folder,
        {QStringLiteral("rev-parse"), QStringLiteral("--show-toplevel")},
        {},
        [this, folder, known](const Git::Result &root) {
            if (!root.ok()) {
                known({.email = {}, .ignoreRevs = {}, .remote = {}, .root = {}, .flags = Repository::NotGit});
                return;
            }
            const QString top{QString::fromUtf8(root.output).trimmed()};
            const QString ignoreRevs{top + QStringLiteral("/.git-blame-ignore-revs")};
            m_git.run(
                folder,
                {QStringLiteral("config"),
                 QStringLiteral("--get-regexp"),
                 QStringLiteral("^(user\\.email|remote\\.origin\\.url)$")},
                {},
                [this, folder, known, ignoreRevs, top](const Git::Result &config) {
                    Repository repository;
                    repository.root = top;
                    for (const QString &line : QString::fromUtf8(config.output).split(u'\n', Qt::SkipEmptyParts)) {
                        const QString value{line.section(u' ', 1)};
                        (line.startsWith(QStringLiteral("user.email")) ? repository.email : repository.remote) = value;
                    }
                    m_git.run(
                        folder,
                        {QStringLiteral("ls-files"), QStringLiteral("--"), QStringLiteral(":/.git-blame-ignore-revs")},
                        {},
                        [known, repository, ignoreRevs](const Git::Result &listed) mutable {
                            if (listed.ok() && !listed.output.trimmed().isEmpty()) {
                                repository.ignoreRevs = ignoreRevs;
                            }
                            known(repository);
                        }
                    );
                }
            );
        }
    );
}

} // namespace kode::plugins::git
