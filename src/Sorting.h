#pragma once

#include <QString>

namespace kode::plugins::sortlines
{

// `text`'s lines in order (by QCollator, numbers by value); a final newline kept.
[[nodiscard]] QString sortedLines(const QString &text);

} // namespace kode::plugins::sortlines
