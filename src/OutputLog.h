#pragma once

#include <QAbstractListModel>
#include <QDateTime>
#include <QJSEngine>
#include <QQmlEngine>
#include <QUrl>
#include <QtQmlIntegration/qqmlintegration.h>

namespace kode::plugins::git
{

// Git Output (docs/GIT.md, "Output"): every git command the plugin runs,
// as typed, with its folder, time, output and error; the last 500, each
// output cut short past a few thousand characters.
class OutputLog : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(qint32 count READ count NOTIFY countChanged)
public:
    enum Role : quint16 {
        CommandRole = Qt::UserRole + 1,
        FolderRole,
        TimeRole,
        OutputRole,
        ErrorRole,
        FailedRole,
        RunningRole,
    };

    // No default: QML makes none of its own, create() gives it the shared one.
    explicit OutputLog(QObject *parent);

    static OutputLog &shared();
    // QML's: the shared one, not owned by the engine.
    static OutputLog *create(QQmlEngine *engine, QJSEngine *script);

    [[nodiscard]] qint32 count() const noexcept { return static_cast<qint32>(m_entries.size()); }
    [[nodiscard]] qint32 rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, qint32 role) const override;
    [[nodiscard]] QHash<qint32, QByteArray> roleNames() const override;

    // A command started; its serial for finished().
    quint64 started(const QUrl &folder, const QStringList &arguments);
    void finished(quint64 serial, const QByteArray &output, const QString &error, qint64 exitCode);
    Q_INVOKABLE void clear();

signals:
    void countChanged();

private:
    struct Entry {
        QString command;
        QString folder;
        QString output;
        QString error;
        QDateTime time;
        quint64 serial{0};
        qint64 exitCode{0};
        bool running{true};
    };

    QList<Entry> m_entries;
    quint64 m_serial{0};
};

} // namespace kode::plugins::git
