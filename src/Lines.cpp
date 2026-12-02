#include "Lines.h"

#include "Sorting.h"

#include <Kode/Sdk/Types.h>

namespace kode::plugins::sortlines
{

Lines::Lines(QObject *parent) : QObject{parent} {}

bool Lines::sort(sdk::DocumentRef *document)
{
    if (document == nullptr || document->loading()) {
        return false;
    }
    const QString text{document->text()};
    const QString sorted{sortedLines(text)};
    if (sorted == text) {
        return false;
    }
    return document->applyEdits(
        QList<sdk::Edit>{sdk::Edit{.position = 0, .count = text.size(), .text = sorted}},
        document->version()
    );
}

} // namespace kode::plugins::sortlines
