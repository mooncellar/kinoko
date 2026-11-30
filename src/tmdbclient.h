// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QList>
#include <QUrl>
#include <QUrlQuery>

#include <functional>
#include <optional>

class QJsonObject;

struct TmdbResult {
    int id = -1;
    QString title = {};
    int year = -1;
    QString overview = {}; // a short plot summary
    QString posterPath = {}; // e.g. "/abc.jpg"; see posterUrl()
    bool isAnime = false; // Japanese animation, see tmdbclient.cpp
};

struct TmdbSeason {
    int number = -1;
    int episodeCount = 0;
};

struct TmdbEpisode {
    int number = -1;
    QString title;
};

/// Full address of a small poster image, or an empty URL if there is none.
QUrl posterUrl(const QString &posterPath);

/// Minimal async client for the TMDB API v3 (https://www.themoviedb.org).
class TmdbClient : public QObject
{
    Q_OBJECT

public:
    explicit TmdbClient(QObject *parent = nullptr);

    using SearchCallback = std::function<void(std::optional<TmdbResult> result, const QString &error)>;
    using ListCallback = std::function<void(const QList<TmdbResult> &results, const QString &error)>;
    using SeasonsCallback = std::function<void(const QList<TmdbSeason> &seasons, const QString &error)>;
    using EpisodesCallback = std::function<void(const QList<TmdbEpisode> &episodes, const QString &error)>;
    using EpisodeCallback = std::function<void(const QString &episodeTitle, const QString &error)>;

    void searchMovie(const QString &title, int year, SearchCallback callback);
    void searchTv(const QString &title, int year, SearchCallback callback);
    /// All results of a search (TMDB returns up to 20), best first.
    void searchAll(bool tv, const QString &title, int year, ListCallback callback);
    /// The seasons of a show, without "Season 0" (specials), in order.
    void seasons(int tvId, SeasonsCallback callback);
    void seasonEpisodes(int tvId, int season, EpisodesCallback callback);
    void episodeTitle(int tvId, int season, int episode, EpisodeCallback callback);

private:
    using ReplyCallback = std::function<void(int httpStatus, const QJsonObject &json, const QString &error)>;

    void get(const QString &path, QUrlQuery query, ReplyCallback callback);
    void search(bool tv, const QString &title, int year, SearchCallback callback);

    QNetworkAccessManager m_network;
};
