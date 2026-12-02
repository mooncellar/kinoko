// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QSet>
#include <QUrl>

#include <optional>
#include <QtQmlIntegration/qqmlintegration.h>

#include "filenameparser.h"

class QFileInfo;

/**
 * The files added to Kinoko, with what was guessed and matched for each one,
 * and the rename preview. Nothing here touches the disk; see Renamer.
 */
class FileListModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    /// How many files "Rename" would rename, and how many it would skip.
    Q_PROPERTY(int renameCount READ renameCount NOTIFY previewChanged)
    Q_PROPERTY(int problemCount READ problemCount NOTIFY previewChanged)
    /// The same for "Rename and Move".
    Q_PROPERTY(int moveCount READ moveCount NOTIFY previewChanged)
    Q_PROPERTY(int moveProblemCount READ moveProblemCount NOTIFY previewChanged)
    /// How many files "Rename and Move" would put into a library folder.
    Q_PROPERTY(int libraryCount READ libraryCount NOTIFY previewChanged)
    /// How many subtitle files "Rename" / "Rename and Move" would take along.
    Q_PROPERTY(int subtitleCount READ subtitleCount NOTIFY previewChanged)
    Q_PROPERTY(int subtitleMoveCount READ subtitleMoveCount NOTIFY previewChanged)

public:
    enum Roles {
        FileNameRole = Qt::UserRole + 1,
        FolderRole,
        FilePathRole,
        SizeTextRole,
        IconNameRole,
        // parsed from the file name
        TitleRole,
        YearRole,
        SeasonRole,
        EpisodeRole,
        LastEpisodeRole,
        AbsoluteEpisodeRole,
        ReleaseGroupRole,
        ResolutionRole,
        // from TMDB
        MatchStateRole,
        MatchedTitleRole,
        MatchedYearRole,
        EpisodeTitleRole,
        IsAnimeRole,
        MatchedSeasonRole,
        MatchedEpisodeRole,
        // preview
        NewNameRole, // the new file name
        NewPathRole, // full path after "Rename"
        MovePathRole, // full path after "Rename and Move"
        MoveFolderRole, // the folder of MovePath
        MovePreviewStateRole, // like PreviewStateRole, for "Rename and Move"
        MovesToLibraryRole, // true if "Rename and Move" puts it somewhere else
        SubtitlesRole, // list of {name, label, newName, renameOk, moveOk} for the subtitles found
        FolderNoteRole, // what "Rename" does with the movie's folder, or ""
        PreviewStateRole,
    };
    Q_ENUM(Roles)

    enum PreviewState {
        NoNewName, // not matched yet, so we can't build a name
        Unchanged, // the file already has the right name
        WillRename,
        Clash, // another file in the list would get the same name
        AlreadyExists, // a different file with that name is already on disk
        SubtitleConflict, // the video is fine, but one of its subtitles would clash
    };
    Q_ENUM(PreviewState)

    enum MatchState {
        NotMatched,
        Searching,
        Matched,
        NotFound,
        Failed,
    };
    Q_ENUM(MatchState)

    struct Match {
        MatchState state = NotMatched;
        int tmdbId = -1;
        QString title = {};
        int year = -1;
        QString episodeTitle = {};
        bool isAnime = false;
        // absolute numbers ("Show - 30") converted to TMDB's season/episode
        int season = -1;
        int episode = -1;
        bool tv = false; // a show rather than a movie
    };

    struct Move {
        QString from;
        QString to;
        bool companion = false; // a subtitle that only moves if its video did
        bool folder = false; // renames a whole folder, not a file
    };

    struct MatchRequest {
        QString path;
        ParsedName parsed;
    };

    explicit FileListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    /// Adds video files; folders are searched recursively. Returns how many were new.
    Q_INVOKABLE int addUrls(const QList<QUrl> &urls);

    Q_INVOKABLE void remove(int row);
    Q_INVOKABLE void clear();

    /// The first file after "afterRow" that couldn't be matched, or -1.
    Q_INVOKABLE int nextUnmatched(int afterRow) const;
    /// For the Change Match dialog.
    Q_INVOKABLE QVariantMap fileAt(int row) const;

    QList<MatchRequest> allFiles() const;
    QList<MatchRequest> unmatchedFiles() const;
    QList<std::pair<MatchRequest, Match>> matchedFiles() const;
    /// No-op if the file has been removed from the list in the meantime.
    void setMatch(const QString &path, const Match &match);

    int renameCount() const;
    int problemCount() const;
    int moveCount() const;
    int moveProblemCount() const;
    int libraryCount() const;
    int subtitleCount() const;
    int subtitleMoveCount() const;
    QList<Move> plannedMoves(bool moveToLibrary) const;
    /// Updates paths after the Renamer moved things on disk.
    void applyMoves(const QList<Move> &moves);

Q_SIGNALS:
    void countChanged();
    void previewChanged();

private:
    struct Subtitle {
        QString path;
        QString tag; // ".en.forced"
        QString extension; // "srt"
        QString newPath = {};
        PreviewState preview = NoNewName;
        QString movePath = {};
        PreviewState movePreview = NoNewName;
    };

    struct Entry {
        QString path;
        QString fileName;
        QString folder;
        qint64 size = 0;
        QString iconName;
        ParsedName parsed;
        Match match = {};
        QString newName = {};
        QString newPath = {};
        PreviewState preview = NoNewName;
        QString movePath = {};
        PreviewState movePreview = NoNewName;
        QList<Subtitle> subtitles = {};
        // "Give each movie its own folder": folderFrom is empty when the
        // movie goes into a new folder rather than renaming its own.
        QString folderFrom = {};
        QString folderTo = {};
        std::optional<bool> ownFolder = {}; // cached isOwnFolder()
    };

    /// Only a folder like "Movie.2010.1080p/" holding just that movie may be renamed.
    bool isOwnFolder(const Entry &entry) const;

    void updatePreview();

    void collectFile(const QFileInfo &info, QList<Entry> &out, QSet<QString> &seen) const;

    QList<Entry> m_entries;
    QSet<QString> m_paths; // for fast "is this file already in the list?" checks
};
