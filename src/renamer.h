// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#pragma once

#include <QFutureWatcher>
#include <QJsonArray>
#include <QObject>
#include <QPointer>
#include <QtQmlIntegration/qqmlintegration.h>

#include <atomic>

#include "filelistmodel.h"

/**
 * The only class that changes anything on disk.
 *
 * - Only touches what the preview shows as "will be renamed".
 * - Never overwrites (enforced by the kernel, see FileOps).
 * - Cross-drive moves are copied and verified before the original goes.
 * - The plan is saved to ~/.local/share/kinoko/rename-history.json before
 *   anything moves, so undo works even after a crash or restart.
 * - Undo only removes folders it created, and only when they're empty.
 *
 * Moves run on a worker thread.
 */
class Renamer : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(FileListModel *model READ model WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    /// e.g. "Undo Renaming 12 Files"
    Q_PROPERTY(QString undoText READ undoText NOTIFY historyChanged)

    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    /// 0.0 to 1.0
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    /// e.g. "Moving “Movie.mkv” (3 of 10)"
    Q_PROPERTY(QString progressText READ progressText NOTIFY progressChanged)

public:
    explicit Renamer(QObject *parent = nullptr);
    ~Renamer() override;

    FileListModel *model() const;
    void setModel(FileListModel *model);

    bool canUndo() const;
    QString undoText() const;
    bool running() const;
    double progress() const;
    QString progressText() const;

    /// Emits finished() when done.
    Q_INVOKABLE void renameAll(bool moveToLibrary);
    /// Reverts the most recent batch. Emits undoFinished().
    Q_INVOKABLE void undoLast();
    /// Stops after the current video; an unfinished copy is discarded.
    Q_INVOKABLE void cancel();

    struct JobResult {
        QList<FileListModel::Move> done;
        QList<FileListModel::Move> failed;
        QString firstError;
        bool cancelled = false;
    };

Q_SIGNALS:
    void modelChanged();
    void historyChanged();
    void runningChanged();
    void progressChanged();
    void finished(int renamed, int failed, const QString &firstError);
    void undoFinished(int restored, int failed, const QString &firstError);

private Q_SLOTS:
    void setProgressFromJob(double progress, const QString &text);

private:
    enum class JobKind { Rename, Undo };

    void startJob(JobKind kind, const QList<FileListModel::Move> &moves);
    void jobFinished();
    void setProgress(double progress, const QString &text);

    static QString historyFile();
    void loadHistory();
    bool saveHistory();

    QPointer<FileListModel> m_model;
    QJsonArray m_history; // oldest first; each entry is one rename batch

    QFutureWatcher<JobResult> m_watcher;
    std::atomic_bool m_cancel = false;
    JobKind m_jobKind = JobKind::Rename;
    double m_progress = 0;
    QString m_progressText;
};
