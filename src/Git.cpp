#include "Git.h"

#include "OutputLog.h"

#include <Kode/Sdk/Process.h>

#include <algorithm>

namespace kode::plugins::git
{

void Git::DeleteLater::operator()(sdk::Process *process) const
{
    process->deleteLater();
}

Git::Git(QObject *parent) : QObject{parent} {}

Git::~Git() = default;

void Git::run(const QUrl &folder, const QStringList &arguments, const QByteArray &input, Done done)
{
    std::unique_ptr<sdk::Process, DeleteLater> process{std::make_unique<sdk::Process>().release()};
    process->setFolder(folder);
    process->setProgram(QStringLiteral("git"));
    // Paths as they are, never quoted; no pager, no prompt; reads never write
    // the index (refreshing it), which the repository's watch would take as a change.
    process->setArguments(
        QStringList{QStringLiteral("--no-optional-locks"), QStringLiteral("-c"), QStringLiteral("core.quotepath=off")} +
        arguments
    );
    process->setEnvironment({{QStringLiteral("GIT_TERMINAL_PROMPT"), QStringLiteral("0")}});
    const sdk::Process *const started{process.get()};
    connect(process.get(), &sdk::Process::finished, this, [this, started] { finished(started); });
    m_runs.push_back(
        {.process = std::move(process),
         .done = std::move(done),
         .serial = OutputLog::shared().started(folder, arguments)}
    );
    sdk::Process &run{*m_runs.back().process};
    run.start();
    if (run.isRunning()) {
        if (!input.isEmpty()) {
            run.write(input);
        }
        run.closeWrite();
    }
}

void Git::finished(const sdk::Process *process)
{
    const auto found{std::ranges::find_if(m_runs, [process](const Run &run) { return run.process.get() == process; })};
    if (found == m_runs.end()) {
        return;
    }
    Run run{std::move(*found)};
    m_runs.erase(found);
    const Result result{
        .output = run.process->readAll(),
        .error = run.process->error().isEmpty() ? QString::fromUtf8(run.process->standardError()).trimmed()
                                                : run.process->error(),
        .exitCode = run.process->exitCode(),
    };
    OutputLog::shared().finished(run.serial, result.output, result.error, result.exitCode);
    run.done(result);
}

void Git::runMerging(const QUrl &folder, const QStringList &arguments, Done done)
{
    run(folder, arguments, {}, [this, folder, done = std::move(done)](const Result &result) mutable {
        if (result.ok()) {
            done(result);
            return;
        }
        run(folder,
            {QStringLiteral("ls-files"), QStringLiteral("--unmerged"), QStringLiteral("-z")},
            {},
            [stopped = result, done = std::move(done)](const Result &unmerged) mutable {
                stopped.conflicted = unmerged.ok() && !unmerged.output.isEmpty() ? 1U : 0U;
                done(stopped);
            });
    });
}

bool stoppedOnConflicts(const Git::Result &result)
{
    return !result.ok() && result.conflicted != 0U;
}

QString messageOf(const Git::Result &result)
{
    const QString error{result.error.trimmed()};
    return error.isEmpty() ? QString::fromUtf8(result.output).trimmed() : error;
}

} // namespace kode::plugins::git
