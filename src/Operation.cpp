#include "Operation.h"

#include <QRegularExpression>

namespace kode::plugins::git
{

namespace
{

constexpr qsizetype shortHash{7};

[[nodiscard]] QString line(const QByteArray &text)
{
    return QString::fromUtf8(text).section(u'\n', 0, 0).trimmed();
}

[[nodiscard]] QString branchOf(const QByteArray &headName)
{
    QString name{line(headName)};
    // HEAD's file: "ref: refs/heads/main".
    if (name.startsWith(QStringLiteral("ref: "))) {
        name = name.sliced(5);
    }
    return name.startsWith(QStringLiteral("refs/heads/")) ? name.sliced(11) : name;
}

[[nodiscard]] QString mergedOf(const QByteArray &message, const QByteArray &head)
{
    static const QRegularExpression merged{
        QStringLiteral(R"(^Merge (?:remote-tracking )?(?:branch|tag|commit) '([^']+)')")
    };
    if (const QRegularExpressionMatch match{merged.match(line(message))}; match.hasMatch()) {
        return match.captured(1);
    }
    return line(head).left(shortHash);
}

[[nodiscard]] bool rebaseApplies(const QStringList &entries)
{
    return entries.contains(QStringLiteral("rebase-apply")) && !entries.contains(QStringLiteral("rebase-merge"));
}

[[nodiscard]] QString rebaseFolder(const QStringList &entries)
{
    return rebaseApplies(entries) ? QStringLiteral("rebase-apply/") : QStringLiteral("rebase-merge/");
}

} // namespace

Operation operationOf(const QStringList &entries)
{
    if (entries.contains(QStringLiteral("rebase-merge")) || entries.contains(QStringLiteral("rebase-apply"))) {
        return Operation::Rebase;
    }
    if (entries.contains(QStringLiteral("MERGE_HEAD"))) {
        return Operation::Merge;
    }
    if (entries.contains(QStringLiteral("CHERRY_PICK_HEAD"))) {
        return Operation::CherryPick;
    }
    if (entries.contains(QStringLiteral("REVERT_HEAD"))) {
        return Operation::Revert;
    }
    return Operation::None;
}

QStringList operationFiles(const QStringList &entries)
{
    switch (operationOf(entries)) {
    case Operation::Merge:
        return {QStringLiteral("MERGE_HEAD"), QStringLiteral("MERGE_MSG"), QStringLiteral("HEAD")};
    case Operation::Rebase: {
        const QString folder{rebaseFolder(entries)};
        const bool applies{rebaseApplies(entries)};
        return {
            folder + QStringLiteral("head-name"),
            folder + QStringLiteral("onto"),
            folder + (applies ? QStringLiteral("next") : QStringLiteral("msgnum")),
            folder + (applies ? QStringLiteral("last") : QStringLiteral("end")),
        };
    }
    case Operation::CherryPick:
        return {QStringLiteral("CHERRY_PICK_HEAD")};
    case Operation::Revert:
        return {QStringLiteral("REVERT_HEAD")};
    case Operation::None:
        return {};
    }
    return {};
}

OperationState operationStateOf(const QStringList &entries, const QList<QByteArray> &texts)
{
    const Operation operation{operationOf(entries)};
    const auto text{[&texts](qsizetype at) { return at < texts.size() ? texts.at(at) : QByteArray{}; }};
    switch (operation) {
    case Operation::Merge:
        return {.subject = mergedOf(text(1), text(0)), .target = branchOf(text(2)), .operation = operation};
    case Operation::Rebase:
        return {
            .subject = branchOf(text(0)),
            .target = line(text(1)).left(shortHash),
            .step = line(text(2)).toInt(),
            .total = line(text(3)).toInt(),
            .operation = operation,
        };
    case Operation::CherryPick:
    case Operation::Revert:
        return {.subject = line(text(0)).left(shortHash), .operation = operation};
    case Operation::None:
        return {};
    }
    return {};
}

QStringList operationArguments(Operation operation, OperationStep step)
{
    QString command;
    switch (operation) {
    case Operation::Merge:
        command = QStringLiteral("merge");
        break;
    case Operation::Rebase:
        command = QStringLiteral("rebase");
        break;
    case Operation::CherryPick:
        command = QStringLiteral("cherry-pick");
        break;
    case Operation::Revert:
        command = QStringLiteral("revert");
        break;
    case Operation::None:
        return {};
    }
    if (operation == Operation::Merge && step == OperationStep::Skip) {
        return {};
    }
    const QString flag{
        step == OperationStep::Continue ? QStringLiteral("--continue")
        : step == OperationStep::Skip   ? QStringLiteral("--skip")
                                        : QStringLiteral("--abort")
    };
    return {QStringLiteral("-c"), QStringLiteral("core.editor=true"), command, flag};
}

} // namespace kode::plugins::git
