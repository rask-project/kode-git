#pragma once

#include <Kode/Sdk/Types.h>

#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>

#include <array>

namespace kode::sdk
{
class DocumentRef;
} // namespace kode::sdk

namespace kode::plugins::git
{

// A document's bands and marks from each part of the plugin that sets them
// (the conflicts' blocks, blame's selected commit, the changed lines), given
// to Kode together: a document has one set of each.
class Decorations : public QObject
{
    Q_OBJECT
public:
    enum class Source : quint8 {
        Conflicts,
        Blame,
        Changes,
    };

    explicit Decorations(QObject *parent = nullptr);

    [[nodiscard]] static Decorations &shared();

    void setBands(sdk::DocumentRef *document, Source source, const QList<sdk::LineBand> &bands);
    // `tip`: the component shown for a clicked mark (the changes'); the last one given stays.
    void setMarks(sdk::DocumentRef *document, Source source, const QList<sdk::LineMark> &marks, QObject *tip = nullptr);

private:
    static constexpr std::size_t sources{3};

    struct Entry {
        std::array<QList<sdk::LineBand>, sources> bands;
        std::array<QList<sdk::LineMark>, sources> marks;
        QPointer<QObject> tip;
    };

    [[nodiscard]] Entry *entryOf(sdk::DocumentRef *document);

    QHash<const sdk::DocumentRef *, Entry> m_entries;
};

} // namespace kode::plugins::git
