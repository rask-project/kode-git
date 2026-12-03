#include "Options.h"

#include <QCoreApplication>
#include <QJSEngine>

#include <memory>

namespace kode::plugins::git
{

Options::Options(QObject *parent) : QObject{parent} {}

Options &Options::shared()
{
    // The application's child: gone with it.
    static Options *const instance{std::make_unique<Options>(QCoreApplication::instance()).release()};
    return *instance;
}

Options *Options::create(QQmlEngine * /*engine*/, QJSEngine * /*script*/)
{
    Options *const options{&shared()};
    QJSEngine::setObjectOwnership(options, QJSEngine::CppOwnership);
    return options;
}

} // namespace kode::plugins::git
