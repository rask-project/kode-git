#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

namespace kode::plugins::git
{

// An operation git stopped in the middle of (conflicts, or a rebase's edit).
enum class Operation : quint8 {
    None,
    Merge,
    Rebase,
    CherryPick,
    Revert,
};

enum class OperationStep : quint8 {
    Continue,
    Skip,
    Abort,
};

struct OperationState {
    // Merge: the branch (or commit) merged; rebase: the branch rebased; cherry-pick, revert: the commit.
    QString subject;
    // Merge: the branch merged into; rebase: the commit it goes onto.
    QString target;
    // A rebase's commit being applied, of how many.
    qint32 step{0};
    qint32 total{0};
    Operation operation{Operation::None};
};

// From the names in the git folder (MERGE_HEAD, rebase-merge…).
[[nodiscard]] Operation operationOf(const QStringList &entries);
// The files (in the git folder) operationStateOf() reads for it, in order.
[[nodiscard]] QStringList operationFiles(const QStringList &entries);
// `texts`: operationFiles()' contents, empty for one that could not be read.
[[nodiscard]] OperationState operationStateOf(const QStringList &entries, const QList<QByteArray> &texts);
// git's arguments (no editor: the message git prepared is kept); empty: no such step (a merge's Skip).
[[nodiscard]] QStringList operationArguments(Operation operation, OperationStep step);

} // namespace kode::plugins::git
