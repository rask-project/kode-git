#include "Sorting.h"

#include <QTest>

using namespace Qt::StringLiterals;
namespace sortlines = kode::plugins::sortlines;

class TestSorting : public QObject
{
    Q_OBJECT

private slots:
    void sortsLines()
    {
        QCOMPARE(sortlines::sortedLines(u"b\na\nc\n"_s), u"a\nb\nc\n"_s);
        QCOMPARE(sortlines::sortedLines(u"item 10\nitem 2"_s), u"item 2\nitem 10"_s);
        QCOMPARE(sortlines::sortedLines(QString{}), QString{});
    }
};

QTEST_GUILESS_MAIN(TestSorting)

#include "tst_sorting.moc"
