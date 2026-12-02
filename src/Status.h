#pragma once

#include <QByteArrayView>
#include <QString>

namespace kode::plugins::git
{

// Where a work tree is, from `git status --porcelain=v2 --branch`.
struct Branch {
    static constexpr quint64 Detached{1U};
    static constexpr quint64 HasUpstream{2U};
    static constexpr quint64 HasChanges{4U};

    // The branch, or the short commit when detached.
    QString name;
    qint64 ahead{0};
    qint64 behind{0};
    quint64 flags{0};

    [[nodiscard]] bool detached() const noexcept { return (flags & Detached) != 0U; }
    [[nodiscard]] bool hasUpstream() const noexcept { return (flags & HasUpstream) != 0U; }
    [[nodiscard]] bool hasChanges() const noexcept { return (flags & HasChanges) != 0U; }
};

[[nodiscard]] Branch parseBranch(QByteArrayView porcelain);

} // namespace kode::plugins::git
