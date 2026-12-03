#include "OutputLog.h"

#include <QCoreApplication>
#include <QDir>

#include <algorithm>
#include <memory>

namespace kode::plugins::git
{

namespace
{

constexpr qsizetype mostEntries{500};
constexpr qsizetype mostOutput{4000};

[[nodiscard]] QString quoted(const QString &argument)
{
    if (!argument.isEmpty() &&
        std::ranges::none_of(argument, [](QChar c) { return c.isSpace() || c == u'\'' || c == u'"'; })) {
        return argument;
    }
    QString escaped{argument};
    escaped.replace(u'\'', QStringLiteral("'\\''"));
    return u'\'' + escaped + u'\'';
}

[[nodiscard]] QString shortened(const QByteArray &bytes)
{
    QString text{QString::fromUtf8(bytes.first(std::min(bytes.size(), mostOutput)))};
    // -z's separators, one per line.
    text.replace(QChar{u'\0'}, u'\n');
    // --format's field and record separators.
    text.replace(QChar{u'\x1f'}, u' ').replace(QChar{u'\x1e'}, u'\n');
    while (text.endsWith(u'\n')) {
        text.chop(1);
    }
    if (bytes.size() > mostOutput) {
        text += OutputLog::tr("\n… %n more bytes", "", static_cast<qint32>(bytes.size() - mostOutput));
    }
    return text;
}

[[nodiscard]] QString folderName(const QUrl &folder)
{
    if (!folder.isLocalFile()) {
        return folder.host() + u':' + folder.path();
    }
    const QString path{folder.toLocalFile()};
    const QString home{QDir::homePath()};
    return path.startsWith(home) ? u'~' + path.sliced(home.size()) : path;
}

} // namespace

OutputLog::OutputLog(QObject *parent) : QAbstractListModel{parent} {}

OutputLog &OutputLog::shared()
{
    // The application's child: gone with it.
    static OutputLog *const instance{std::make_unique<OutputLog>(QCoreApplication::instance()).release()};
    return *instance;
}

OutputLog *OutputLog::create(QQmlEngine * /*engine*/, QJSEngine * /*script*/)
{
    OutputLog *const log{&shared()};
    QJSEngine::setObjectOwnership(log, QJSEngine::CppOwnership);
    return log;
}

qint32 OutputLog::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant OutputLog::data(const QModelIndex &index, qint32 role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const Entry &entry{m_entries.at(index.row())};
    switch (role) {
    case CommandRole:
        return entry.command;
    case FolderRole:
        return entry.folder;
    case TimeRole:
        return QLocale{}.toString(entry.time.time(), QLocale::ShortFormat);
    case OutputRole:
        return entry.output;
    case ErrorRole:
        return entry.error;
    case FailedRole:
        return !entry.running && entry.exitCode != 0;
    case RunningRole:
        return entry.running;
    default:
        return {};
    }
}

QHash<qint32, QByteArray> OutputLog::roleNames() const
{
    return {
        {CommandRole, "command"},
        {FolderRole, "folder"},
        {TimeRole, "time"},
        {OutputRole, "output"},
        {ErrorRole, "error"},
        {FailedRole, "failed"},
        {RunningRole, "running"},
    };
}

quint64 OutputLog::started(const QUrl &folder, const QStringList &arguments)
{
    if (m_entries.size() >= mostEntries) {
        beginRemoveRows({}, 0, 0);
        m_entries.removeFirst();
        endRemoveRows();
    }
    QStringList words{QStringLiteral("git")};
    std::ranges::transform(arguments, std::back_inserter(words), quoted);
    const auto row{static_cast<qint32>(m_entries.size())};
    beginInsertRows({}, row, row);
    m_entries.append({
        .command = words.join(u' '),
        .folder = folderName(folder),
        .output = {},
        .error = {},
        .time = QDateTime::currentDateTime(),
        .serial = ++m_serial,
    });
    endInsertRows();
    emit countChanged();
    return m_serial;
}

void OutputLog::finished(quint64 serial, const QByteArray &output, const QString &error, qint64 exitCode)
{
    const auto found{std::ranges::find(m_entries, serial, &Entry::serial)};
    if (found == m_entries.end()) {
        return;
    }
    found->output = shortened(output);
    found->error = error.trimmed();
    found->exitCode = exitCode;
    found->running = false;
    const QModelIndex changed{index(static_cast<qint32>(found - m_entries.begin()))};
    emit dataChanged(changed, changed);
}

void OutputLog::clear()
{
    beginResetModel();
    m_entries.clear();
    endResetModel();
    emit countChanged();
}

} // namespace kode::plugins::git
