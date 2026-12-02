#pragma once

#include <Kode/Sdk/DocumentRef.h>

#include <QObject>
#include <QtQmlIntegration/qqmlintegration.h>

namespace kode::plugins::sortlines
{

// The command's work, in C++: QML calls it with the document.
class Lines : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
public:
    explicit Lines(QObject *parent = nullptr);

    // The document's lines sorted, one undo step; false when there is nothing to do.
    Q_INVOKABLE static bool sort(kode::sdk::DocumentRef *document);
};

} // namespace kode::plugins::sortlines
