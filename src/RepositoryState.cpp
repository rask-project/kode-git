#include "RepositoryState.h"

#include "Events.h"

#include <Kode/Sdk/Files.h>

#include <QGuiApplication>

#include <algorithm>

namespace kode::plugins::git
{

namespace
{

[[nodiscard]] QString messageOf(const Git::Result &result)
{
    const QString error{result.error.trimmed()};
    return error.isEmpty() ? QString::fromUtf8(result.output).trimmed() : error;
}

} // namespace

RepositoryState::RepositoryState(QObject *parent) : QObject{parent}
{
    m_refresh.setSingleShot(true);
    m_refresh.setInterval(100);
    connect(&m_refresh, &QTimer::timeout, this, &RepositoryState::read);
    connect(&Events::shared(), &Events::indexChanged, &m_refresh, qOverload<>(&QTimer::start));
    connect(&Events::shared(), &Events::headChanged, &m_refresh, qOverload<>(&QTimer::start));
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive) {
            m_refresh.start();
        }
    });
}

void RepositoryState::setRoot(const QUrl &root)
{
    if (root == m_root) {
        return;
    }
    m_root = root;
    m_gitFolder.clear();
    ++m_generation;
    apply({});
    emit rootChanged();
    m_refresh.start();
}

QString RepositoryState::title() const
{
    const OperationState &state{m_state};
    switch (state.operation) {
    case Operation::Merge:
        return state.target.isEmpty() ? tr("Merging %1").arg(state.subject)
                                      : tr("Merging %1 into %2").arg(state.subject, state.target);
    case Operation::Rebase:
        return tr("Rebasing %1 onto %2").arg(state.subject, state.target);
    case Operation::CherryPick:
        return tr("Cherry-picking %1").arg(state.subject);
    case Operation::Revert:
        return tr("Reverting %1").arg(state.subject);
    case Operation::None:
        return {};
    }
    return {};
}

QString RepositoryState::progress() const
{
    if (m_state.operation != Operation::Rebase || m_state.total <= 0) {
        return {};
    }
    return tr("%1 of %2").arg(m_state.step).arg(m_state.total);
}

QString RepositoryState::badge() const
{
    switch (m_state.operation) {
    case Operation::Merge:
        return tr("MERGING");
    case Operation::Rebase:
        return m_state.total > 0 ? tr("REBASING %1/%2").arg(m_state.step).arg(m_state.total) : tr("REBASING");
    case Operation::CherryPick:
        return tr("CHERRY-PICKING");
    case Operation::Revert:
        return tr("REVERTING");
    case Operation::None:
        return {};
    }
    return {};
}

bool RepositoryState::canSkip() const noexcept
{
    return m_state.operation != Operation::None && m_state.operation != Operation::Merge;
}

void RepositoryState::read()
{
    if (m_root.isEmpty()) {
        return;
    }
    const quint64 generation{m_generation};
    if (m_gitFolder.isEmpty()) {
        // A worktree's own folder: its operation is its own.
        m_git.run(
            m_root,
            {QStringLiteral("rev-parse"), QStringLiteral("--absolute-git-dir")},
            {},
            [this, generation](const Git::Result &result) {
                if (generation != m_generation || !result.ok()) {
                    return;
                }
                m_gitFolder = m_root;
                m_gitFolder.setPath(QString::fromUtf8(result.output).trimmed());
                read();
            }
        );
        return;
    }
    sdk::Files::list(
        m_gitFolder,
        this,
        [this, generation](const std::expected<QList<sdk::FileEntry>, QString> &listed) {
            if (generation != m_generation || !listed) {
                return;
            }
            QStringList entries;
            entries.reserve(listed->size());
            std::ranges::transform(*listed, std::back_inserter(entries), &sdk::FileEntry::name);
            readFiles(entries);
        }
    );
}

void RepositoryState::readFiles(const QStringList &entries)
{
    const QStringList files{operationFiles(entries)};
    const quint64 serial{++m_readSerial};
    if (files.isEmpty()) {
        apply({});
        return;
    }
    // Each file's text in its place; the state once all are read (a later read drops this one).
    m_entries = entries;
    m_texts = QList<QByteArray>(files.size());
    m_left = files.size();
    for (qsizetype at{0}; at < files.size(); ++at) {
        sdk::Files::read(
            inGitFolder(files.at(at)),
            this,
            [this, serial, at](const std::expected<QByteArray, QString> &bytes) {
                if (serial != m_readSerial) {
                    return;
                }
                if (bytes) {
                    m_texts[at] = *bytes;
                }
                if (--m_left == 0) {
                    apply(operationStateOf(m_entries, m_texts));
                }
            }
        );
    }
}

void RepositoryState::apply(const OperationState &state)
{
    const bool same{
        state.operation == m_state.operation && state.subject == m_state.subject && state.target == m_state.target &&
        state.step == m_state.step && state.total == m_state.total
    };
    if (same) {
        return;
    }
    m_state = state;
    emit changed();
}

void RepositoryState::continueOperation()
{
    run(OperationStep::Continue);
}

void RepositoryState::skip()
{
    run(OperationStep::Skip);
}

void RepositoryState::abort()
{
    run(OperationStep::Abort);
}

void RepositoryState::run(OperationStep step)
{
    const QStringList arguments{operationArguments(m_state.operation, step)};
    if (arguments.isEmpty() || busy()) {
        return;
    }
    m_busy = 1U;
    emit busyChanged();
    m_git.run(m_root, arguments, {}, [this](const Git::Result &result) {
        m_busy = 0U;
        emit busyChanged();
        if (!result.ok()) {
            emit failed(messageOf(result));
        }
        // Files, the index and HEAD moved: everything read again.
        emit Events::shared().headChanged();
        emit Events::shared().indexChanged();
    });
}

QUrl RepositoryState::inGitFolder(const QString &name) const
{
    QUrl url{m_gitFolder};
    url.setPath(m_gitFolder.path() + u'/' + name);
    return url;
}

} // namespace kode::plugins::git
