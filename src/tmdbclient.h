// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QList>
#include <QUrl>
#include <QUrlQuery>

#include "titles.h"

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
    bool placeholder = false; // "Episode 5": TMDB has no title in this language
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
    using TitleInfoCallback = std::function<void(const TitleInfo &info, const QString &error)>;

    void searchMovie(const QString &title, int year, SearchCallback callback);
    void searchTv(const QString &title, int year, SearchCallback callback);
    /// All results of a search (TMDB returns up to 20), best first.
    void searchAll(bool tv, const QString &title, int year, ListCallback callback);
    /// The seasons of a show, without "Season 0" (specials), in order.
    void seasons(int tvId, SeasonsCallback callback);
    /// Episode names in @p language (a code like "es-ES", or just "ja").
    void seasonEpisodes(int tvId, int season, const QString &language, EpisodesCallback callback);
    /// The original title and all translated titles.
    void titleInfo(bool tv, int id, TitleInfoCallback callback);

private:
    using ReplyCallback = std::function<void(int httpStatus, const QJsonObject &json, const QString &error)>;

    /// An empty language means Settings::requestLanguage().
    void get(const QString &path, QUrlQuery query, ReplyCallback callback, const QString &language = {});
    void search(bool tv, const QString &title, int year, SearchCallback callback);

    QNetworkAccessManager m_network;
};
