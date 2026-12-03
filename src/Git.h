#pragma once

#include <QByteArray>
#include <QObject>
#include <QStringList>
#include <QUrl>

#include <functional>
#include <memory>
#include <vector>

namespace kode::sdk
{
class Process;
} // namespace kode::sdk

namespace kode::plugins::git
{

// Runs the user's git where a folder is (here, or on its host for an
// ssh:// one), through Kode's Process: one process per run, its output
// given to `done` once it exits.
class Git : public QObject
{
    Q_OBJECT
public:
    struct Result {
        QByteArray output;
        QString error;
        // -1: it did not run or end by itself.
        qint32 exitCode{-1};
        // runMerging(): it stopped with unmerged files (conflicts), whatever git's language.
        quint32 conflicted{0U};

        [[nodiscard]] bool ok() const noexcept { return exitCode == 0; }
    };
    using Done = std::function<void(const Result &)>;

    explicit Git(QObject *parent = nullptr);
    ~Git() override;
    Git(const Git &) = delete;
    Git &operator=(const Git &) = delete;
    Git(Git &&) = delete;
    Git &operator=(Git &&) = delete;

    // `input` written to its stdin, which then closes.
    void run(const QUrl &folder, const QStringList &arguments, const QByteArray &input, Done done);
    // As run(), for what may stop on conflicts (merge, rebase, cherry-pick, revert, stash pop): on a failure
    // the index's unmerged entries are listed, `conflicted` set when there are any.
    void runMerging(const QUrl &folder, const QStringList &arguments, Done done);

private:
    struct DeleteLater {
        void operator()(sdk::Process *process) const;
    };
    struct Run {
        std::unique_ptr<sdk::Process, DeleteLater> process;
        Done done;
        // Its entry in Git Output.
        quint64 serial{0};
    };

    void finished(const sdk::Process *process);

    std::vector<Run> m_runs;
};

// A merge, rebase, cherry-pick, revert or stash pop that stopped on
// conflicts: not a failure to tell, the conflicts are resolved in place.
[[nodiscard]] bool stoppedOnConflicts(const Git::Result &result);
// What git said: its error, else its output.
[[nodiscard]] QString messageOf(const Git::Result &result);

} // namespace kode::plugins::git
