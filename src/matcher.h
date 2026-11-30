// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#pragma once

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QtQmlIntegration/qqmlintegration.h>

#include "filelistmodel.h"
#include "anilistclient.h"
#include "tmdbclient.h"

/// Matches the files of a FileListModel against TMDB (and AniList for titles).
class Matcher : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(FileListModel *model READ model WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)

public:
    explicit Matcher(QObject *parent = nullptr);

    FileListModel *model() const;
    void setModel(FileListModel *model);

    bool running() const;

    Q_INVOKABLE void matchAll();

    /// A manual pick; alsoForSameTitle applies it to the rest of the season too.
    Q_INVOKABLE void useMatch(const QString &path, bool tv, int tmdbId, const QString &title, int year, bool isAnime, bool alsoForSameTitle);

Q_SIGNALS:
    void modelChanged();
    void runningChanged();
    /// At most once per run.
    void errorOccurred(const QString &message);
    void finished(int matched, int total);

private:
    void matchFile(const FileListModel::MatchRequest &request);
    static QString cacheKey(bool tv, const QString &title, int year);
    void applyMatch(const FileListModel::MatchRequest &request, const FileListModel::Match &match);
    void lookUpShowOrMovie(bool tv, const QString &title, int year, bool askAniList, const TmdbClient::SearchCallback &callback);
    void searchWithAniList(bool tv, const QString &title, const TmdbClient::SearchCallback &callback);
    using EpisodeCallback = std::function<void(int season, int episode, const QString &episodeTitle)>;
    void episodeForAbsoluteNumber(int tvId, int absolute, const EpisodeCallback &callback);
    void withSeasons(int tvId, const std::function<void()> &then);
    void withSeasonEpisodes(int tvId, int season, const std::function<void()> &then);
    void fileDone(bool matched);
    void reportError(const QString &message);

    TmdbClient m_tmdb;
    QPointer<FileListModel> m_model;

    int m_pending = 0;
    int m_total = 0;
    int m_matched = 0;
    bool m_errorReported = false;

    // One search per show, not per episode; m_waiting holds requests for a
    // search that's still in flight.
    QHash<QString, std::optional<TmdbResult>> m_searchCache;
    QHash<QString, QList<TmdbClient::SearchCallback>> m_waiting;

    QHash<int, QList<TmdbSeason>> m_seasons;
    QHash<int, QList<std::function<void()>>> m_seasonsWaiting;
    QHash<QString, QList<TmdbEpisode>> m_episodes; // key: "tvId|season"
    QHash<QString, QList<std::function<void()>>> m_episodesWaiting;
};
