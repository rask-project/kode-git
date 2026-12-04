#include "Decorations.h"

#include <Kode/Sdk/DocumentRef.h>

#include <QCoreApplication>

#include <memory>
#include <numeric>

namespace kode::plugins::git
{

namespace
{

template <typename T> [[nodiscard]] QList<T> joined(const std::array<QList<T>, 3> &each)
{
    return std::accumulate(each.begin(), each.end(), QList<T>{}, [](QList<T> all, const QList<T> &part) {
        all.append(part);
        return all;
    });
}

} // namespace

Decorations::Decorations(QObject *parent) : QObject{parent} {}

Decorations &Decorations::shared()
{
    // The application's child: gone with it.
    static Decorations *const instance{std::make_unique<Decorations>(QCoreApplication::instance()).release()};
    return *instance;
}

Decorations::Entry *Decorations::entryOf(sdk::DocumentRef *document)
{
    if (document == nullptr) {
        return nullptr;
    }
    if (!m_entries.contains(document)) {
        connect(document, &QObject::destroyed, this, [this, document] { m_entries.remove(document); });
    }
    return &m_entries[document];
}

void Decorations::setBands(sdk::DocumentRef *document, Source source, const QList<sdk::LineBand> &bands)
{
    Entry *const entry{entryOf(document)};
    if (entry == nullptr) {
        return;
    }
    entry->bands.at(static_cast<std::size_t>(source)) = bands;
    document->setBands(joined(entry->bands));
}

void Decorations::setMarks(sdk::DocumentRef *document, Source source, const QList<sdk::LineMark> &marks, QObject *tip)
{
    Entry *const entry{entryOf(document)};
    if (entry == nullptr) {
        return;
    }
    entry->marks.at(static_cast<std::size_t>(source)) = marks;
    if (tip != nullptr) {
        entry->tip = tip;
    }
    document->setMarks(joined(entry->marks), entry->tip);
}

} // namespace kode::plugins::git
