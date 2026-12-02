#include "Sorting.h"

#include <QCollator>
#include <QStringList>

#include <algorithm>

namespace kode::plugins::sortlines
{

QString sortedLines(const QString &text)
{
    const bool newline{text.endsWith(u'\n')};
    QStringList lines{(newline ? text.chopped(1) : text).split(u'\n')};
    QCollator collator;
    collator.setNumericMode(true);
    std::ranges::stable_sort(lines, [&collator](const QString &a, const QString &b) { return collator(a, b); });
    return lines.join(u'\n') + (newline ? QStringLiteral("\n") : QString{});
}

} // namespace kode::plugins::sortlines
