#include "Blamer.h"

#include "Options.h"

#include "Events.h"

#include <Kode/Sdk/DocumentRef.h>
#include <Kode/Sdk/Types.h>
#include <Kode/Sdk/Workspace.h>

#include <QDateTime>
#include <QGuiApplication>

#include <algorithm>

namespace kode::plugins::git
{

namespace
{

// Larger documents are not blamed: git takes long, and the column would be huge.
constexpr qint64 mostLines{20'000};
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
    blame(workspace->activeDocument());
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

QVariantMap Blamer::commit(const QString &hash) const
{
    const Entry *const entry{activeEntry()};
    if (entry == nullptr) {
        return {};
    }
    const auto found{std::ranges::find(entry->blame.commits, hash, &Commit::hash)};
    if (found == entry->blame.commits.end()) {
        return {};
    }
    constexpr qint64 millisecondsPerSecond{1000};
    return {
        {QStringLiteral("hash"), found->hash},
        {QStringLiteral("author"), found->author},
        {QStringLiteral("email"), found->email},
        {QStringLiteral("time"), found->time * millisecondsPerSecond},
        {QStringLiteral("summary"), found->summary},
        {QStringLiteral("uncommitted"), found->uncommitted()},
    };
}

void Blamer::lineHistory(qint32 line) const
{
    const sdk::Workspace *const workspace{sdk::Workspace::shared()};
    const sdk::DocumentRef *const document{workspace != nullptr ? workspace->activeDocument() : nullptr};
    if (document != nullptr && line >= 0) {
        Events::shared().askLines(document->url(), line + 1, line + 1);
    }
}

void Blamer::requestDetails(const QString &hash)
{
    const Entry *const entry{activeEntry()};
    if (entry == nullptr || entry->document == nullptr) {
        return;
    }
    const QUrl folder{folderOf(*entry->document)};
    const QString link{commitLink(m_repositories.value(folder).remote, hash)};
    m_git.run(
        folder,
        {QStringLiteral("show"), QStringLiteral("-s"), QStringLiteral("--format=%B"), hash},
        {},
        [this, hash, link](const Git::Result &result) {
            emit detailsFound(hash, result.ok() ? QString::fromUtf8(result.output).trimmed() : QString{}, link);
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
    if (document == nullptr || document->url().isEmpty() || document->lineCount() > mostLines) {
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
    QStringList arguments{QStringLiteral("blame"), QStringLiteral("--porcelain")};
    if (ignoreWhitespace()) {
        arguments.append(QStringLiteral("-w"));
    }
    if (!repository.ignoreRevs.isEmpty()) {
        arguments.append({QStringLiteral("--ignore-revs-file"), repository.ignoreRevs});
    }
    arguments.append(
        {QStringLiteral("--contents"), QStringLiteral("-"), QStringLiteral("--"), document.url().fileName()}
    );
    const qint64 version{document.version()};
    m_git.run(
        folder,
        arguments,
        document.text().toUtf8(),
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
    QList<sdk::LabelRun> runs;
    runs.reserve(entry.blame.runs.size());
    std::ranges::transform(entry.blame.runs, std::back_inserter(runs), [](const BlameRun &run) {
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
                known({.email = {}, .ignoreRevs = {}, .remote = {}, .flags = Repository::NotGit});
                return;
            }
            const QString ignoreRevs{
                QString::fromUtf8(root.output).trimmed() + QStringLiteral("/.git-blame-ignore-revs")
            };
            m_git.run(
                folder,
                {QStringLiteral("config"),
                 QStringLiteral("--get-regexp"),
                 QStringLiteral("^(user\\.email|remote\\.origin\\.url)$")},
                {},
                [this, folder, known, ignoreRevs](const Git::Result &config) {
                    Repository repository;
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
