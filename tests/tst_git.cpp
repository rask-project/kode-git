#include "Blame.h"
#include "Status.h"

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
    void readsTheBranch();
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

void TestGit::readsTheBranch()
{
    const Branch branch{parseBranch("# branch.oid 1234567890abcdef\n"
                                    "# branch.head feature/blame\n"
                                    "# branch.upstream origin/feature/blame\n"
                                    "# branch.ab +2 -1\n"
                                    "1 .M N... 100644 100644 100644 aaa bbb src/a.cpp\n")};
    QCOMPARE(branch.name, u"feature/blame"_s);
    QCOMPARE(branch.ahead, 2);
    QCOMPARE(branch.behind, 1);
    QVERIFY(branch.hasUpstream());
    QVERIFY(branch.hasChanges());
    QVERIFY(!branch.detached());

    const Branch detached{parseBranch("# branch.oid 1234567890abcdef\n# branch.head (detached)\n")};
    QVERIFY(detached.detached());
    QCOMPARE(detached.name, u"1234567"_s);
    QVERIFY(!detached.hasUpstream());
    QVERIFY(!detached.hasChanges());

    QVERIFY(parseBranch("").name.isEmpty());
}

QTEST_GUILESS_MAIN(TestGit)
#include "tst_git.moc"
