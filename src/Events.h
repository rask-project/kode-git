#pragma once

#include <QObject>

namespace kode::plugins::git
{

// What the plugin itself changed in a repository (a change staged, a
// commit), for what shows its state (the branch, the tree, blame) to read it again.
class Events : public QObject
{
    Q_OBJECT
public:
    explicit Events(QObject *parent = nullptr);

    [[nodiscard]] static Events &shared();

signals:
    void indexChanged();
    // A commit: the index changed too.
    void headChanged();
};

} // namespace kode::plugins::git
