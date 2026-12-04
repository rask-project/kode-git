#include "Blame.h"
#include "ConflictText.h"
#include "Groups.h"
#include "Hunks.h"
#include "Log.h"
#include "Operation.h"
#include "Refs.h"
#include "Stash.h"
#include "Status.h"

#include <QDateTime>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace kode::plugins::git;

class TestGit : public QObject
{
    Q_OBJECT
private slots:
    void readsBlame();
    void refusesWhatIsNotBlame();
    void tellsTimeAsAgo();
    void writesLabels();
    void linksCommitsOnTheirSite();
    void colorsByAge();
    void readsTheStatus();
    void marksChanges();
    void patchesOneChange();
    void groupsTheChanges();
    void readsTheBranches();
    void readsTheWorktrees();
    void readsTheHistory();
    void readsTheOperation();
    void resolvesConflicts();
    void readsTheStashes();
    void readsWhereLinesCameFrom();
    void linksLinesOnTheirSite();
    void findsTheHunkOfALine();
    void stagesSelectedLines();
    void tellsConflictSides();
    void filtersHistoryByPath();
    void readsGitsVersion();
};

namespace
{

constexpr qint64 day{86'400};

// Lines 1-2 and 4 by one commit, 3 by another, 5 not committed.
const QByteArray porcelain{"1111111111111111111111111111111111111111 1 1 2\n"
                           "author Ann Smith\n"
                           "author-mail <ann@example.com>\n"
                           "author-time 1700000000\n"
                           "author-tz +0100\n"
                           "summary Start the parser\n"
                           "filename src/parser.cpp\n"
                           "\tint main()\n"
                           "1111111111111111111111111111111111111111 2 2\n"
                           "\t{\n"
                           "2222222222222222222222222222222222222222 5 3 1\n"
                           "author Bob Jones\n"
                           "author-mail <bob@example.com>\n"
                           "author-time 1710000000\n"
                           "summary Return early\n"
                           "previous 1111111111111111111111111111111111111111 src/parser.cpp\n"
                           "filename src/parser.cpp\n"
                           "\t    return 0;\n"
                           "1111111111111111111111111111111111111111 3 4 1\n"
                           "\t}\n"
                           "0000000000000000000000000000000000000000 5 5 1\n"
                           "author Not Committed Yet\n"
                           "author-mail <not.committed.yet>\n"
                           "author-time 1720000000\n"
                           "summary Version of src/parser.cpp from src/parser.cpp\n"
                           "filename src/parser.cpp\n"
                           "\t// new\n"};

} // namespace

void TestGit::readsBlame()
{
    const std::optional<Blame> blame{parseBlame(porcelain)};
    QVERIFY(blame.has_value());
    QCOMPARE(blame->commits.size(), 3);
    const Commit &ann{blame->commits.at(0)};
    QCOMPARE(ann.author, u"Ann Smith"_s);
    QCOMPARE(ann.email, u"ann@example.com"_s);
    QCOMPARE(ann.time, 1'700'000'000);
    QCOMPARE(ann.summary, u"Start the parser"_s);
    QVERIFY(!ann.uncommitted());
    QVERIFY(blame->commits.at(2).uncommitted());

    // Consecutive lines of a commit are one run.
    QCOMPARE(blame->runs.size(), 4);
    QCOMPARE(blame->runs.at(0).line, 0);
    QCOMPARE(blame->runs.at(0).count, 2);
    QCOMPARE(blame->runs.at(0).commit, 0);
    QCOMPARE(blame->runs.at(1).line, 2);
    QCOMPARE(blame->runs.at(1).commit, 1);
    QCOMPARE(blame->runs.at(2).line, 3);
    QCOMPARE(blame->runs.at(2).commit, 0);
    QCOMPARE(blame->runs.at(3).commit, 2);
}

void TestGit::refusesWhatIsNotBlame()
{
    QVERIFY(!parseBlame("fatal: no such path 'x' in HEAD\n").has_value());
    // A header without its line.
    QVERIFY(!parseBlame("1111111111111111111111111111111111111111 1 1 1\nauthor Ann\n").has_value());
    QVERIFY(parseBlame("").has_value());
}

void TestGit::tellsTimeAsAgo()
{
    constexpr qint64 now{1'800'000'000};
    QCOMPARE(relativeTime(now - 10, now), u"just now"_s);
    QCOMPARE(relativeTime(now - 60, now), u"1 minute ago"_s);
    QCOMPARE(relativeTime(now - (5 * 3600), now), u"5 hours ago"_s);
    QCOMPARE(relativeTime(now - (3 * day), now), u"3 days ago"_s);
    QCOMPARE(relativeTime(now - (21 * day), now), u"3 weeks ago"_s);
    QCOMPARE(relativeTime(now - (100 * day), now), u"3 months ago"_s);
    QCOMPARE(relativeTime(now - (800 * day), now), u"2 years ago"_s);
    // A clock behind the commit's.
    QCOMPARE(relativeTime(now + 100, now), u"just now"_s);
}

void TestGit::writesLabels()
{
    const Commit ann{
        .hash = u"1111111111111111111111111111111111111111"_s,
        .author = u"Ann Smith"_s,
        .email = u"ann@example.com"_s,
        .summary = u"Start the parser"_s,
        .time = 1'700'000'000,
    };
    const qint64 now{ann.time + (3 * day)};
    QCOMPARE(annotation(ann, u"bob@example.com"_s, now), u"Ann Smith, 3 days ago • Start the parser"_s);
    QCOMPARE(annotation(ann, u"ANN@example.com"_s, now), u"You, 3 days ago • Start the parser"_s);
    const Commit uncommitted{.hash = QString{40, u'0'}, .author = {}, .email = {}, .summary = {}};
    QCOMPARE(annotation(uncommitted, {}, now), u"You • Uncommitted changes"_s);
    QCOMPARE(
        annotation(ann, {}, now, u"${summary} (${author}, ${date})"_s, false),
        u"Start the parser (Ann Smith, "_s + QDateTime::fromSecsSinceEpoch(ann.time).toString(u"yyyy-MM-dd"_s) + u")"_s
    );
    QVERIFY(!annotation(ann, {}, now, u"${ago}"_s, true).contains(u"ago"_s));

    const QString column{columnText(ann, {}, 6)};
    QVERIFY(column.endsWith(u" Ann S…"_s));
    QCOMPARE(column.size(), 10 + 1 + 6);
    QCOMPARE(columnText(uncommitted, {}, 6), u"Uncommitted"_s);
}

void TestGit::linksCommitsOnTheirSite()
{
    const QString hash{u"abc123"_s};
    QCOMPARE(
        commitLink(u"git@github.com:rask-project/kode.git"_s, hash),
        u"https://github.com/rask-project/kode/commit/abc123"_s
    );
    QCOMPARE(
        commitLink(u"https://github.com/rask-project/kode"_s, hash),
        u"https://github.com/rask-project/kode/commit/abc123"_s
    );
    QCOMPARE(
        commitLink(u"ssh://git@gitlab.com/group/sub/repo.git"_s, hash),
        u"https://gitlab.com/group/sub/repo/-/commit/abc123"_s
    );
    QCOMPARE(
        commitLink(u"git@bitbucket.org:team/repo.git"_s, hash),
        u"https://bitbucket.org/team/repo/commits/abc123"_s
    );
    QVERIFY(commitLink(u"git@example.com:team/repo.git"_s, hash).isEmpty());
    QVERIFY(commitLink({}, hash).isEmpty());
}

void TestGit::colorsByAge()
{
    QCOMPARE(ageColor(100, 0, 100), u"#ff9f0a"_s);
    QCOMPARE(ageColor(0, 0, 100), u"#5e7ce2"_s);
    // One commit only: the newest's.
    QCOMPARE(ageColor(5, 5, 5), u"#ff9f0a"_s);
}

void TestGit::readsTheStatus()
{
    const QByteArray porcelain{"# branch.oid 1234567890abcdef\0"
                               "# branch.head feature/blame\0"
                               "# branch.upstream origin/feature/blame\0"
                               "# branch.ab +2 -1\0"
                               "1 .M N... 100644 100644 100644 aaa bbb src/a file.cpp\0"
                               "1 A. N... 000000 100644 100644 000 ccc src/new.cpp\0"
                               "2 R. N... 100644 100644 100644 ddd ddd R100 src/moved.cpp\0src/old.cpp\0"
                               "u UU N... 100644 100644 100644 100644 e1 e2 e3 src/both.cpp\0"
                               "? notes.txt\0"
                               "! build/\0"_ba};
    const Status status{parseStatus(porcelain)};
    QCOMPARE(status.branch.name, u"feature/blame"_s);
    QCOMPARE(status.branch.ahead, 2);
    QCOMPARE(status.branch.behind, 1);
    QVERIFY(status.branch.hasUpstream());
    QVERIFY(status.branch.hasChanges());
    QVERIFY(!status.branch.detached());
    QCOMPARE(status.files.size(), 6);
    QCOMPARE(status.files.at(0).path, u"src/a file.cpp"_s);
    QCOMPARE(status.files.at(0).kind, FileState::Kind::Modified);
    QCOMPARE(status.files.at(1).kind, FileState::Kind::Added);
    // A rename's original path is not a file of its own.
    QCOMPARE(status.files.at(2).path, u"src/moved.cpp"_s);
    QCOMPARE(status.files.at(2).kind, FileState::Kind::Renamed);
    QCOMPARE(status.files.at(3).path, u"src/both.cpp"_s);
    QCOMPARE(status.files.at(3).kind, FileState::Kind::Conflicted);
    QCOMPARE(status.files.at(4).kind, FileState::Kind::Untracked);
    QCOMPARE(status.files.at(5).path, u"build/"_s);
    QCOMPARE(status.files.at(5).kind, FileState::Kind::Ignored);
    QCOMPARE(status.files.at(0).staged, '.');
    QCOMPARE(status.files.at(0).unstaged, 'M');
    QVERIFY(!status.files.at(0).isStaged());
    QVERIFY(status.files.at(1).isStaged());
    QVERIFY(!status.files.at(3).isStaged());
    QVERIFY(!status.files.at(4).isUnstaged());
    QVERIFY(!status.branch.noCommits());
    QCOMPARE(lookOf(FileState::Kind::Modified).letter, u"M"_s);
    QVERIFY(lookOf(FileState::Kind::Ignored).letter.isEmpty());

    const QByteArray detachedOutput{"# branch.oid 1234567890abcdef\0# branch.head (detached)\0! build/\0"_ba};
    const Status detached{parseStatus(detachedOutput)};
    QVERIFY(detached.branch.detached());
    QCOMPARE(detached.branch.name, u"1234567"_s);
    // Ignored files are no changes.
    QVERIFY(!detached.branch.hasChanges());
    QVERIFY(parseStatus("").branch.name.isEmpty());
}

void TestGit::marksChanges()
{
    // Line 1 changed, lines 3-4 added, a line removed before 6, two after the last (7 lines).
    const QList<Hunk> hunks{
        {.before = 1, .beforeCount = 1, .after = 1, .afterCount = 1},
        {.before = 3, .beforeCount = 0, .after = 3, .afterCount = 2},
        {.before = 4, .beforeCount = 1, .after = 6, .afterCount = 0},
        {.before = 8, .beforeCount = 2, .after = 7, .afterCount = 0},
    };
    const QList<Mark> marks{marksOf(hunks, 7)};
    QCOMPARE(marks.size(), 4);
    QCOMPARE(marks.at(0).kind, Mark::Changed);
    QCOMPARE(marks.at(1).kind, Mark::Added);
    QCOMPARE(marks.at(1).count, 2);
    QCOMPARE(marks.at(2).kind, Mark::RemovedAbove);
    QCOMPARE(marks.at(2).line, 6);
    QCOMPARE(marks.at(3).kind, Mark::RemovedBelow);
    QCOMPARE(marks.at(3).line, 6);

    QCOMPARE(hunkAt(hunks, 4, 7), 1);
    QCOMPARE(hunkAt(hunks, 2, 7), -1);
    QCOMPARE(hunkAt(hunks, 1, 7), 0);
    QCOMPARE(linesOf(u"a\nb"_s), (QStringList{u"a\n"_s, u"b"_s}));
}

void TestGit::patchesOneChange()
{
    const QStringList base{linesOf(u"1\n2\n3\n4\n5\n6\n7\n8\n"_s)};
    const QStringList lines{linesOf(u"1\n2\n3\n4\nFIVE\n6\n7\n8\nnine"_s)};
    const QByteArray header{"diff --git a/src/a.txt b/src/a.txt\n--- a/src/a.txt\n+++ b/src/a.txt\n"};
    // Three lines of the index around it.
    QCOMPARE(
        patchOf(u"src/a.txt"_s, {.before = 4, .beforeCount = 1, .after = 4, .afterCount = 1}, base, lines),
        header + "@@ -2,7 +2,7 @@\n 2\n 3\n 4\n-5\n+FIVE\n 6\n 7\n 8\n"
    );
    // At the end: fewer; a last line without its '\n' says so.
    QCOMPARE(
        patchOf(u"src/a.txt"_s, {.before = 8, .beforeCount = 0, .after = 8, .afterCount = 1}, base, lines),
        header + "@@ -6,3 +6,4 @@\n 6\n 7\n 8\n+nine\n\\ No newline at end of file\n"
    );
    // At the start.
    QCOMPARE(
        patchOf(u"src/a.txt"_s, {.before = 0, .beforeCount = 1, .after = 0, .afterCount = 0}, base, lines),
        header + "@@ -1,4 +1,3 @@\n-1\n 2\n 3\n 4\n"
    );
}

void TestGit::groupsTheChanges()
{
    const QByteArray porcelain{"# branch.oid (initial)\0"
                               "# branch.head main\0"
                               "1 MM N... 100644 100644 100644 aaa bbb src/both.cpp\0"
                               "1 A. N... 000000 100644 100644 000 ccc new.cpp\0"
                               "1 .D N... 100644 100644 000000 ddd ddd gone.cpp\0"
                               "u UU N... 100644 100644 100644 100644 e1 e2 e3 merged.cpp\0"
                               "? notes.txt\0"_ba};
    const Status status{parseStatus(porcelain)};
    QVERIFY(status.branch.noCommits());

    const QList<Row> rows{rowsOf(status.files, 0U)};
    QStringList shown;
    std::ranges::transform(rows, std::back_inserter(shown), [](const Row &row) {
        return row.isGroup ? u"#%1:%2"_s.arg(static_cast<qint32>(row.group)).arg(row.count) : row.letter + row.name;
    });
    // Conflicts, Staged, Changes, Untracked, each by path; a file staged and changed again in both.
    QCOMPARE(
        shown,
        (QStringList{
            u"#0:1"_s,
            u"!merged.cpp"_s,
            u"#1:2"_s,
            u"Anew.cpp"_s,
            u"Mboth.cpp"_s,
            u"#2:2"_s,
            u"Dgone.cpp"_s,
            u"Mboth.cpp"_s,
            u"#3:1"_s,
            u"Unotes.txt"_s
        })
    );
    QVERIFY(rows.at(3).folder.isEmpty());
    QCOMPARE(rows.at(4).folder, u"src"_s);

    // A collapsed group keeps its title and count.
    const QList<Row> folded{rowsOf(status.files, 1U << static_cast<quint32>(Group::Staged))};
    QCOMPARE(folded.size(), rows.size() - 2);
    QVERIFY(folded.at(2).collapsed);
    QCOMPARE(folded.at(2).count, 2);

    QCOMPARE(pathsIn(status.files, Group::Changes), (QStringList{u"src/both.cpp"_s, u"gone.cpp"_s}));
    QCOMPARE(pathsIn(status.files, Group::Untracked), QStringList{u"notes.txt"_s});
    QVERIFY(rowsOf({}, 0U).isEmpty());
}

void TestGit::readsTheBranches()
{
    const QByteArray output{" \0refs/heads/feature\0origin/feature\0ahead 2, behind 1\0/work/feature\n"
                            "*\0refs/heads/main\0origin/main\0\0/work/app\n"
                            " \0refs/heads/old\0origin/old\0gone\0\n"
                            " \0refs/remotes/origin/HEAD\0\0\0\n"
                            " \0refs/remotes/origin/main\0\0\0\n"_ba};
    const QList<BranchRef> branches{refsOf(output)};
    QCOMPARE(branches.size(), 4);
    QCOMPARE(branches.at(0).name, u"main"_s);
    QVERIFY(branches.at(0).current());
    QCOMPARE(branches.at(1).name, u"feature"_s);
    QCOMPARE(branches.at(1).ahead, 2);
    QCOMPARE(branches.at(1).behind, 1);
    QCOMPARE(branches.at(1).worktree, u"/work/feature"_s);
    QCOMPARE(branches.at(2).flags & BranchRef::Gone, BranchRef::Gone);
    QCOMPARE(branches.at(3).name, u"origin/main"_s);
    QVERIFY(branches.at(3).remote());
}

void TestGit::readsTheWorktrees()
{
    const QByteArray output{
        "worktree /work/app\0HEAD 1111\0branch refs/heads/main\0\0"
        "worktree /work/app-worktrees/feature-x\0HEAD 2222\0branch refs/heads/feature/x\0locked on a disk\0\0"
        "worktree /gone\0HEAD 3333\0detached\0prunable gitdir file points to non-existent location\0\0"_ba
    };
    const QList<WorktreeRef> worktrees{worktreesOf(output)};
    QCOMPARE(worktrees.size(), 3);
    QVERIFY(worktrees.at(0).main());
    QCOMPARE(worktrees.at(0).branch, u"main"_s);
    QCOMPARE(worktrees.at(1).branch, u"feature/x"_s);
    QVERIFY(worktrees.at(1).locked());
    QCOMPARE(worktrees.at(1).lockReason, u"on a disk"_s);
    QVERIFY(!worktrees.at(1).main());
    QVERIFY(worktrees.at(2).missing());
    QCOMPARE(worktrees.at(2).flags & WorktreeRef::Detached, WorktreeRef::Detached);
    QCOMPARE(worktreeFolder(u"/work/app"_s, u"feature/x"_s), u"/work/app-worktrees/feature-x"_s);
    QCOMPARE(
        worktreeAddArguments(WorktreeBranch::New, u"x"_s, u"/w/x"_s, {}),
        (QStringList{u"worktree"_s, u"add"_s, u"-b"_s, u"x"_s, u"/w/x"_s})
    );
    QCOMPARE(worktreeAddArguments(WorktreeBranch::New, u"x"_s, u"/w/x"_s, u"v1.0"_s).last(), u"v1.0"_s);
    QCOMPARE(
        worktreeAddArguments(WorktreeBranch::Local, u"main"_s, u"/w/m"_s, {}),
        (QStringList{u"worktree"_s, u"add"_s, u"/w/m"_s, u"main"_s})
    );
    QCOMPARE(
        worktreeAddArguments(WorktreeBranch::Remote, u"origin/feat/a"_s, u"/w/a"_s, {}),
        (QStringList{u"worktree"_s, u"add"_s, u"--track"_s, u"-b"_s, u"feat/a"_s, u"/w/a"_s, u"origin/feat/a"_s})
    );
}

void TestGit::readsTheHistory()
{
    const QByteArray log{"\x1e"
                         "a1b2c3d4\x1f"
                         "a1b2c3d\x1f"
                         "p1 p2\x1f"
                         "Ana\x1f"
                         "ana@x\x1f"
                         "1700000000\x1f"
                         "HEAD -> main\x1f"
                         "Merge x\n"
                         "\x1e"
                         "e5f6\x1f"
                         "e5f\x1f"
                         "\x1f"
                         "Bo\x1f"
                         "bo@x\x1f"
                         "1600000000\x1f"
                         "\x1f"
                         "First\n\ndiff --git a/x b/x\n@@ -1 +1 @@\n"};
    const QList<CommitRef> commits{commitsOf(log)};
    QCOMPARE(commits.size(), 2);
    QCOMPARE(commits.at(0).hash, u"a1b2c3d4"_s);
    QCOMPARE(commits.at(0).parents, (QStringList{u"p1"_s, u"p2"_s}));
    QCOMPARE(commits.at(0).refs, u"HEAD -> main"_s);
    QCOMPARE(commits.at(0).summary, u"Merge x"_s);
    QCOMPARE(commits.at(0).time, 1700000000);
    QVERIFY(commits.at(1).parents.isEmpty());
    QCOMPARE(commits.at(1).summary, u"First"_s);

    const QList<ChangedFile> files{changedFilesOf(QByteArrayView{"M\0a.txt\0R087\0old.cpp\0new.cpp\0A\0b c\0", 35})};
    QCOMPARE(files.size(), 3);
    QCOMPARE(files.at(1).status, u'R');
    QCOMPARE(files.at(1).oldPath, u"old.cpp"_s);
    QCOMPARE(files.at(1).path, u"new.cpp"_s);
    QCOMPARE(files.at(2).path, u"b c"_s);

    QCOMPARE(
        logArguments({.path = u"a.txt"_s, .skip = 50}).mid(3),
        (QStringList{u"--skip=50"_s, u"--follow"_s, u"--"_s, u"a.txt"_s})
    );
    QCOMPARE(logArguments({.path = u"a.txt"_s, .first = 3, .last = 7}).last(), u"-L3,7:a.txt"_s);
    QCOMPARE(logArguments({.filter = u"@ana"_s}).last(), u"--author=ana"_s);
    QCOMPARE(logArguments({.filter = u"fix"_s}).last(), u"--grep=fix"_s);
}

void TestGit::readsTheOperation()
{
    QCOMPARE(operationOf({u"HEAD"_s, u"index"_s}), Operation::None);

    const QStringList merging{u"HEAD"_s, u"MERGE_HEAD"_s, u"MERGE_MSG"_s};
    QCOMPARE(operationFiles(merging), (QStringList{u"MERGE_HEAD"_s, u"MERGE_MSG"_s, u"HEAD"_s}));
    const OperationState merge{operationStateOf(
        merging,
        {"a1b2c3d4e5\n", "Merge branch 'feature/x'\n\n# Conflicts:\n", "ref: refs/heads/main\n"}
    )};
    QCOMPARE(merge.operation, Operation::Merge);
    QCOMPARE(merge.subject, u"feature/x"_s);
    QCOMPARE(merge.target, u"main"_s);
    QCOMPARE(operationStateOf(merging, {"a1b2c3d4e5\n", "", "ref: refs/heads/main\n"}).subject, u"a1b2c3d"_s);

    const QStringList rebasing{u"HEAD"_s, u"rebase-merge"_s};
    QCOMPARE(operationFiles(rebasing).at(2), u"rebase-merge/msgnum"_s);
    const OperationState rebase{operationStateOf(rebasing, {"refs/heads/topic\n", "f00dbabe99\n", "3\n", "7\n"})};
    QCOMPARE(rebase.operation, Operation::Rebase);
    QCOMPARE(rebase.subject, u"topic"_s);
    QCOMPARE(rebase.target, u"f00dbab"_s);
    QCOMPARE(rebase.step, 3);
    QCOMPARE(rebase.total, 7);
    QCOMPARE(operationFiles({u"rebase-apply"_s}).at(3), u"rebase-apply/last"_s);

    QCOMPARE(operationStateOf({u"CHERRY_PICK_HEAD"_s}, {"0123456789\n"}).subject, u"0123456"_s);
    QCOMPARE(
        operationArguments(Operation::CherryPick, OperationStep::Continue),
        (QStringList{u"-c"_s, u"core.editor=true"_s, u"cherry-pick"_s, u"--continue"_s})
    );
    QVERIFY(operationArguments(Operation::Merge, OperationStep::Skip).isEmpty());
    QCOMPARE(operationArguments(Operation::Rebase, OperationStep::Abort).last(), u"--abort"_s);
}

void TestGit::resolvesConflicts()
{
    const QString text{u"a\n<<<<<<< HEAD\nmine\n=======\ntheirs\n>>>>>>> feature\nb\n"
                       u"<<<<<<< HEAD\nx\n||||||| base\no\n=======\ny\n>>>>>>> feature"_s};
    const QList<Conflict> conflicts{conflictsIn(text)};
    QCOMPARE(conflicts.size(), 2);
    QCOMPARE(conflicts.at(0).start, 1);
    QCOMPARE(conflicts.at(0).separator, 3);
    QCOMPARE(conflicts.at(0).end, 5);
    QCOMPARE(conflicts.at(0).base, -1);
    QCOMPARE(conflicts.at(1).base, 9);

    const auto applied{[&text](const Conflict &conflict, ConflictSide side) {
        const Resolution resolution{resolve(text, conflict, side)};
        return QString{text}.replace(resolution.position, resolution.count, resolution.text);
    }};
    QCOMPARE(applied(conflicts.at(0), ConflictSide::Current).first(12), u"a\nmine\nb\n<<<"_s);
    QVERIFY(applied(conflicts.at(0), ConflictSide::Incoming).startsWith(u"a\ntheirs\nb\n"_s));
    QVERIFY(applied(conflicts.at(0), ConflictSide::Both).startsWith(u"a\nmine\ntheirs\nb\n"_s));
    // The last block, without a newline after it; the base left out.
    QVERIFY(applied(conflicts.at(1), ConflictSide::Both).endsWith(u"b\nx\ny\n"_s));

    // Not blocks: a marker missing, a longer run of '=', a marker inside a line.
    QVERIFY(conflictsIn(u"<<<<<<< HEAD\nx\n>>>>>>> f\n"_s).isEmpty());
    QVERIFY(conflictsIn(u"<<<<<<< HEAD\nx\n========\ny\n>>>>>>> f\n"_s).isEmpty());
    QVERIFY(conflictsIn(u"a <<<<<<< b\n=======\n>>>>>>> f\n"_s).isEmpty());
}

void TestGit::readsTheStashes()
{
    const QList<StashEntry> stashes{stashesOf("stash@{0}\x1f"
                                              "0a0a\x1f"
                                              "1700000100\x1f"
                                              "On feature/x: half the parser\0"
                                              "stash@{1}\x1f"
                                              "1b1b\x1f"
                                              "1700000000\x1f"
                                              "WIP on main: a1b2c3d Fix the build\0"_ba)};
    QCOMPARE(stashes.size(), 2);
    QCOMPARE(stashes.at(0).ref, u"stash@{0}"_s);
    QCOMPARE(stashes.at(1).hash, u"1b1b"_s);
    QCOMPARE(stashes.at(0).branch, u"feature/x"_s);
    QCOMPARE(stashes.at(0).message, u"half the parser"_s);
    QCOMPARE(stashes.at(0).time, 1700000100);
    QCOMPARE(stashes.at(1).branch, u"main"_s);
    QCOMPARE(stashes.at(1).message, u"Fix the build"_s);
    QVERIFY(stashesOf("").isEmpty());
}

void TestGit::readsWhereLinesCameFrom()
{
    const std::optional<Blame> blame{parseBlame(porcelain)};
    QVERIFY(blame.has_value());
    QCOMPARE(blame->commits.at(0).path, u"src/parser.cpp"_s);
    // Line 3 was its commit's line 5.
    QCOMPARE(blame->runs.at(1).origin, 4);
    QCOMPARE(blame->runs.at(2).origin, 2);
    // Ann's lines 1-2 then 4 (her 3): not one run, as they do not follow.
    const std::optional<Blame> apart{parseBlame("1111111111111111111111111111111111111111 1 1 2\n"
                                                "author Ann\n"
                                                "filename a\n"
                                                "\tx\n"
                                                "1111111111111111111111111111111111111111 5 2\n"
                                                "\ty\n")};
    QVERIFY(apart.has_value());
    QCOMPARE(apart->runs.size(), 2);
    // The gutter's blocks join them again.
    const QList<BlameRun> joined{joinedRuns(apart->runs)};
    QCOMPARE(joined.size(), 1);
    QCOMPARE(joined.front().count, 2);
}

void TestGit::linksLinesOnTheirSite()
{
    const QString hash{u"abc123"_s};
    QCOMPARE(
        lineLink(u"git@github.com:rask-project/kode.git"_s, hash, u"src/a b.cpp"_s, 9),
        u"https://github.com/rask-project/kode/blob/abc123/src/a%20b.cpp#L10"_s
    );
    QCOMPARE(
        lineLink(u"https://gitlab.com/group/repo.git"_s, hash, u"x.cpp"_s, 0),
        u"https://gitlab.com/group/repo/-/blob/abc123/x.cpp#L1"_s
    );
    QCOMPARE(
        lineLink(u"git@bitbucket.org:team/repo.git"_s, hash, u"x.cpp"_s, 4),
        u"https://bitbucket.org/team/repo/src/abc123/x.cpp#lines-5"_s
    );
    QVERIFY(lineLink(u"git@example.com:a/b.git"_s, hash, u"x"_s, 0).isEmpty());
}

void TestGit::findsTheHunkOfALine()
{
    const QByteArray patch{"diff --git a/x b/x\n"
                           "--- a/x\n"
                           "+++ b/x\n"
                           "@@ -2 +2 @@ int f()\n"
                           "-    return 1;\n"
                           "+    return 2;\n"
                           "@@ -9,0 +10,2 @@\n"
                           "+// one\n"
                           "+// two\n"};
    QCOMPARE(hunkAround(patch, 1), u"-    return 1;\n+    return 2;"_s);
    QCOMPARE(hunkAround(patch, 10), u"+// one\n+// two"_s);
    QVERIFY(hunkAround(patch, 4).isEmpty());
    QCOMPARE(hunkAround(patch, 9, 1), u"+// one"_s);
    QCOMPARE(hunkAround(patch, 10, 1), u"+// two"_s);
    // A file the commit added: the lines around the one asked, not its start.
    QByteArray added{"@@ -0,0 +1,40 @@\n"};
    for (qint32 index{1}; index <= 40; ++index) {
        added += "+line " + QByteArray::number(index) + "\n";
    }
    QCOMPARE(hunkAround(added, 19, 3), u"+line 19\n+line 20\n+line 21"_s);
    QCOMPARE(hunkAround(added, 0, 2), u"+line 1\n+line 2"_s);
    QCOMPARE(hunkAround(added, 39, 2), u"+line 39\n+line 40"_s);
}

void TestGit::stagesSelectedLines()
{
    const QStringList base{linesOf(u"a\nb\nc\nd\ne\n"_s)};
    // b changed, a line added after d, e removed.
    const QStringList lines{linesOf(u"a\nB\nc\nd\nnew\n"_s)};
    const QList<Hunk> hunks{
        {.before = 1, .beforeCount = 1, .after = 1, .afterCount = 1},
        {.before = 4, .beforeCount = 1, .after = 4, .afterCount = 1},
    };
    // Only B.
    QCOMPARE(stagedText(base, lines, hunks, 1, 1), u"a\nB\nc\nd\ne\n"_s);
    // Only the second change: "new" replaces "e".
    QCOMPARE(stagedText(base, lines, hunks, 4, 4), u"a\nb\nc\nd\nnew\n"_s);
    // All of it: the document's text.
    QCOMPARE(stagedText(base, lines, hunks, 0, 4), lines.join(QString{}));
    // Nothing selected: the index's.
    QCOMPARE(stagedText(base, lines, hunks, 2, 3), base.join(QString{}));

    // Two lines became three: the first two pair, the third is added.
    const QStringList grown{linesOf(u"a\nX\nY\nZ\nd\ne\n"_s)};
    const QList<Hunk> growth{{.before = 1, .beforeCount = 2, .after = 1, .afterCount = 3}};
    QCOMPARE(stagedText(base, grown, growth, 2, 2), u"a\nb\nY\nd\ne\n"_s);
    QCOMPARE(stagedText(base, grown, growth, 3, 3), u"a\nb\nc\nZ\nd\ne\n"_s);

    // Lines removed: staged when their mark's line is selected.
    const QStringList shrunk{linesOf(u"a\nd\ne\n"_s)};
    const QList<Hunk> removal{{.before = 1, .beforeCount = 2, .after = 1, .afterCount = 0}};
    QCOMPARE(stagedText(base, shrunk, removal, 1, 1), shrunk.join(QString{}));
    QCOMPARE(stagedText(base, shrunk, removal, 0, 0), base.join(QString{}));

    // A last line without its newline, then more.
    QCOMPARE(
        stagedText(
            linesOf(u"a"_s),
            linesOf(u"a\nb"_s),
            {{.before = 0, .beforeCount = 1, .after = 0, .afterCount = 2}},
            1,
            1
        ),
        u"a\nb"_s
    );
}

void TestGit::tellsConflictSides()
{
    const QString text{u"x\n<<<<<<< HEAD\nmine\n||||||| base\nold\n=======\ntheirs\n>>>>>>> feature\ny\n"_s};
    const QList<Conflict> conflicts{conflictsIn(text)};
    QCOMPARE(conflicts.size(), 1);
    const ConflictSides sides{sidesOf(text, conflicts.front())};
    QCOMPARE(sides.current, u"mine\n"_s);
    QCOMPARE(sides.incoming, u"theirs\n"_s);
}

void TestGit::filtersHistoryByPath()
{
    const QStringList byPath{logArguments({.path = {}, .filter = u"/src/editor"_s})};
    QVERIFY(byPath.endsWith(u":(top)src/editor"_s));
    QVERIFY(!byPath.join(u' ').contains(u"--grep"_s));
    // A file's history keeps its own path: the filter is a message there.
    const QStringList inFile{logArguments({.path = u"a.cpp"_s, .filter = u"/x"_s})};
    QVERIFY(inFile.contains(u"--grep=/x"_s));
    QVERIFY(!inFile.join(u' ').contains(u":(top)"_s));
}

void TestGit::readsGitsVersion()
{
    QCOMPARE(gitVersionOf("git version 2.39.3 (Apple Git-146)\n"), QVersionNumber(2, 39, 3));
    QCOMPARE(gitVersionOf("git version 2.20.1\n"), QVersionNumber(2, 20, 1));
    QVERIFY(gitVersionOf("git version 2.20.1").normalized() < leastGit);
    QVERIFY(gitVersionOf("bash: git: command not found").isNull());
}

QTEST_GUILESS_MAIN(TestGit)
#include "tst_git.moc"
