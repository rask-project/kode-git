#include "Events.h"

#include <QCoreApplication>

#include <memory>

namespace kode::plugins::git
{

Events::Events(QObject *parent) : QObject{parent} {}

Events &Events::shared()
{
    // The application's child: gone with it.
    static Events *const instance{std::make_unique<Events>(QCoreApplication::instance()).release()};
    return *instance;
}

} // namespace kode::plugins::git
