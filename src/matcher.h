// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#pragma once

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QtQmlIntegration/qqmlintegration.h>

#include "anilistclient.h"
#include "filelistmodel.h"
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
    using Done = std::function<void()>;
    using TitleCallback = std::function<void(const QString &title)>;
    using EpisodeCallback = std::function<void(int season, int episode)>;

    void matchFile(const FileListModel::MatchRequest &request);
    static QString cacheKey(bool tv, const QString &title, int year);
    /// Sets the match, then fills in the title in the chosen language and the episode.
    void applyMatch(const FileListModel::MatchRequest &request, const FileListModel::Match &match, const Done &done = {});
    /// Settings changed: fetch new titles for everything already matched.
    void refreshTitles();
    void lookUpShowOrMovie(bool tv, const QString &title, int year, bool askAniList, const TmdbClient::SearchCallback &callback);
    void searchWithAniList(bool tv, const QString &title, const TmdbClient::SearchCallback &callback);

    void localTitle(const FileListModel::Match &match, const TitleCallback &callback);
    void episodeTitle(int tvId, int season, int episode, const QString &language, const TitleCallback &callback);
    void episodeForAbsoluteNumber(int tvId, int absolute, const QString &language, const EpisodeCallback &callback);
    /// The language for episode names: a code, never "original".
    QString episodeLanguage(int tvId) const;

    /// Runs @p then once @p key is cached; only the first caller starts @p fetch.
    void whenFetched(const QString &key, bool cached, const std::function<void(const Done &finish)> &fetch, const Done &then);
    void withTitleInfo(bool tv, int id, const Done &then);
    void withSeasons(int tvId, const Done &then);
    void withSeasonEpisodes(int tvId, int season, const QString &language, const Done &then);
    static QString episodesKey(int tvId, int season, const QString &language);

    void fileDone(bool matched);
    void reportError(const QString &message);

    TmdbClient m_tmdb;
    QPointer<FileListModel> m_model;

    int m_pending = 0;
    int m_total = 0;
    int m_matched = 0;
    int m_refreshing = 0;
    bool m_errorReported = false;

    // One search per show, not per episode; m_waiting holds requests for a
    // search that's still in flight.
    QHash<QString, std::optional<TmdbResult>> m_searchCache;
    QHash<QString, QList<TmdbClient::SearchCallback>> m_waiting;

    QHash<QString, QList<Done>> m_inFlight; // see whenFetched()
    QHash<QString, TitleInfo> m_titleInfo; // key: "tv|id" or "movie|id"
    QHash<int, QList<TmdbSeason>> m_seasons;
    QHash<QString, QList<TmdbEpisode>> m_episodes; // key: episodesKey()
};
