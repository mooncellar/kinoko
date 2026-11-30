// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#include "renamer.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QtConcurrentRun>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

#include <KLocalizedString>

#include "fileops.h"

#include <algorithm>

using namespace Qt::Literals::StringLiterals;

namespace
{
constexpr qsizetype maxHistory = 50;

// Folders that don't exist yet for this path, deepest first.
QStringList missingFolders(const QString &filePath)
{
    QStringList missing;
    QString dir = QFileInfo(filePath).absolutePath();
    while (!QFileInfo::exists(dir)) {
        missing.append(dir);
        const QString parent = QFileInfo(dir).path();
        if (parent == dir) {
            break; // reached "/"
        }
        dir = parent;
    }
    return missing;
}
}

Renamer::Renamer(QObject *parent)
    : QObject(parent)
{
    loadHistory();
    connect(&m_watcher, &QFutureWatcher<JobResult>::finished, this, &Renamer::jobFinished);
}

Renamer::~Renamer()
{
    // Quitting mid-move: finish the current file cleanly, then stop.
    m_cancel = true;
    m_watcher.waitForFinished();
}

FileListModel *Renamer::model() const
{
    return m_model;
}

void Renamer::setModel(FileListModel *model)
{
    if (m_model != model) {
        m_model = model;
        Q_EMIT modelChanged();
    }
}

bool Renamer::canUndo() const
{
    return !m_history.isEmpty();
}

QString Renamer::undoText() const
{
    if (m_history.isEmpty()) {
        return i18nc("@action", "Undo Rename");
    }
    const int count = static_cast<int>(m_history.last().toObject().value("moves"_L1).toArray().size());
    return i18ncp("@action", "Undo Renaming %1 File", "Undo Renaming %1 Files", count);
}

bool Renamer::running() const
{
    return m_watcher.isRunning();
}

double Renamer::progress() const
{
    return m_progress;
}

QString Renamer::progressText() const
{
    return m_progressText;
}

void Renamer::setProgress(double progress, const QString &text)
{
    m_progress = progress;
    m_progressText = text;
    Q_EMIT progressChanged();
}

void Renamer::cancel()
{
    m_cancel = true;
}

void Renamer::renameAll(bool moveToLibrary)
{
    if (!m_model || running()) {
        return;
    }
    const QList<FileListModel::Move> planned = m_model->plannedMoves(moveToLibrary);
    if (planned.isEmpty()) {
        return;
    }

    // Save the plan before touching anything, so undo survives a crash.
    QJsonArray moves;
    QStringList createdFolders;
    for (const auto &move : planned) {
        QJsonObject entry{{"from"_L1, move.from}, {"to"_L1, move.to}};
        if (move.folder) {
            entry.insert("folder"_L1, true);
        }
        moves.append(entry);
        for (const QString &folder : missingFolders(move.to)) {
            if (!createdFolders.contains(folder)) {
                createdFolders.append(folder);
            }
        }
    }
    m_history.append(QJsonObject{
        {"time"_L1, QDateTime::currentDateTime().toString(Qt::ISODate)},
        {"moves"_L1, moves},
        {"createdFolders"_L1, QJsonArray::fromStringList(createdFolders)},
    });
    if (!saveHistory()) {
        m_history.removeLast();
        Q_EMIT finished(0, static_cast<int>(planned.size()), i18n("Could not save the undo history, so nothing was renamed."));
        return;
    }
    Q_EMIT historyChanged();

    startJob(JobKind::Rename, planned);
}

void Renamer::undoLast()
{
    if (m_history.isEmpty() || running()) {
        return;
    }

    const QJsonArray moves = m_history.last().toObject().value("moves"_L1).toArray();
    QList<FileListModel::Move> backwards;
    for (qsizetype i = moves.size() - 1; i >= 0; --i) {
        const QJsonObject move = moves.at(i).toObject();
        backwards.append({move.value("to"_L1).toString(), move.value("from"_L1).toString(), false, move.value("folder"_L1).toBool()});
    }
    startJob(JobKind::Undo, backwards);
}

// Worker thread: only talk to the Renamer through queued calls.
static Renamer::JobResult runJob(bool undo, const QList<FileListModel::Move> &moves, const std::atomic_bool *cancel, Renamer *renamer)
{
    Renamer::JobResult result;

    qint64 totalBytes = 0;
    for (const auto &move : moves) {
        totalBytes += QFileInfo(move.from).size();
    }
    qint64 bytesBefore = 0; // of the files already handled

    QElapsedTimer sinceUpdate;
    sinceUpdate.start();
    auto report = [&](qint64 bytesDone, const QString &text, bool force) {
        // ~10 updates a second is plenty
        if (force || sinceUpdate.elapsed() > 100) {
            sinceUpdate.restart();
            const double fraction = totalBytes > 0 ? double(bytesBefore + bytesDone) / double(totalBytes) : 0.0;
            QMetaObject::invokeMethod(renamer, "setProgressFromJob", Qt::QueuedConnection, Q_ARG(double, fraction), Q_ARG(QString, text));
        }
    };

    bool videoMoved = true; // did the video these subtitles belong to move?
    for (qsizetype i = 0; i < moves.size(); ++i) {
        const auto &move = moves.at(i);
        // Only cancel between videos, so subtitles aren't left behind.
        if (cancel->load() && !move.companion) {
            result.cancelled = true;
            break;
        }
        if (move.companion && !videoMoved) {
            continue; // the video stayed, so its subtitles stay too
        }

        const qint64 size = QFileInfo(move.from).size();
        const QString text = i18nc("@info:progress", "Moving “%1” (%2 of %3)", QFileInfo(move.from).fileName(), i + 1, moves.size());
        report(0, text, true);

        QString error;
        if (undo && !QFileInfo::exists(move.from)) {
            // never moved, or moved elsewhere since
            bytesBefore += size;
            continue;
        } else if (undo && QFileInfo::exists(move.to)) {
            error = i18n("“%1” already exists.", move.to);
        } else if (!QDir().mkpath(QFileInfo(move.to).absolutePath())) {
            error = i18n("Could not create the folder for “%1”.", QFileInfo(move.to).fileName());
        } else {
            // folders are only ever renamed in place, never copied
            error = move.folder ? FileOps::moveFile(move.from, move.to) : FileOps::moveFileAnywhere(move.from, move.to, cancel, [&](qint64 done) {
                report(done, text, false);
            });
        }
        bytesBefore += size;

        if (!move.companion) {
            videoMoved = error.isEmpty();
        }
        if (error.isEmpty()) {
            result.done.append(move);
        } else if (cancel->load()) {
            result.cancelled = true; // the file being copied stays where it was
            break;
        } else {
            result.failed.append(move);
            if (result.firstError.isEmpty()) {
                result.firstError = error;
            }
        }
    }
    return result;
}

void Renamer::startJob(JobKind kind, const QList<FileListModel::Move> &moves)
{
    m_jobKind = kind;
    m_cancel = false;
    setProgress(0, {});
    m_watcher.setFuture(QtConcurrent::run(runJob, kind == JobKind::Undo, moves, &m_cancel, this));
    Q_EMIT runningChanged();
}

void Renamer::setProgressFromJob(double progress, const QString &text)
{
    setProgress(progress, text);
}

void Renamer::jobFinished()
{
    const JobResult result = m_watcher.result();
    Q_EMIT runningChanged();

    if (m_history.isEmpty()) {
        return; // can't happen, but don't crash
    }
    QJsonObject batch = m_history.last().toObject();

    // Clean up folders we created that ended up empty (rmdir fails otherwise).
    const QJsonArray folders = batch.value("createdFolders"_L1).toArray();
    for (const QJsonValue &folder : folders) {
        QDir().rmdir(folder.toString()); // only succeeds if the folder is empty
    }

    if (m_jobKind == JobKind::Undo) {
        // Keep whatever couldn't be moved back, so undo can be retried.
        QJsonArray stillToUndo;
        const QJsonArray moves = batch.value("moves"_L1).toArray();
        for (const QJsonValue &value : moves) {
            const QString from = value.toObject().value("from"_L1).toString();
            const QString to = value.toObject().value("to"_L1).toString();
            const bool movedBack = std::ranges::any_of(result.done, [&](const auto &move) {
                return move.from == to && move.to == from;
            });
            if (!movedBack && QFileInfo::exists(to)) {
                stillToUndo.append(value);
            }
        }
        if (stillToUndo.isEmpty()) {
            m_history.removeLast();
        } else {
            batch.insert("moves"_L1, stillToUndo);
            m_history.last() = batch;
        }
        saveHistory();
        Q_EMIT historyChanged();
    }

    if (m_model) {
        m_model->applyMoves(result.done);
    }
    setProgress(0, {});

    const int failed = static_cast<int>(result.failed.size());
    const QString error = result.cancelled && result.firstError.isEmpty() ? i18n("Cancelled.") : result.firstError;
    const int notDone = result.cancelled ? std::max(failed, 1) : failed;
    if (m_jobKind == JobKind::Rename) {
        Q_EMIT finished(static_cast<int>(result.done.size()), notDone, error);
    } else {
        Q_EMIT undoFinished(static_cast<int>(result.done.size()), notDone, error);
    }
}

QString Renamer::historyFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/kinoko/rename-history.json"_s;
}

void Renamer::loadHistory()
{
    QFile file(historyFile());
    if (file.open(QIODevice::ReadOnly)) {
        m_history = QJsonDocument::fromJson(file.readAll()).array();
    }
}

bool Renamer::saveHistory()
{
    while (m_history.size() > maxHistory) {
        m_history.removeFirst();
    }

    const QString path = historyFile();
    QDir().mkpath(QFileInfo(path).absolutePath());

    // QSaveFile: never a half-written history file.
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    file.write(QJsonDocument(m_history).toJson());
    return file.commit();
}
