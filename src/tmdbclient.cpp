// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#include "tmdbclient.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>

#include <KLocalizedString>

#include "settings.h"

#include <algorithm>

using namespace Qt::Literals::StringLiterals;

QUrl posterUrl(const QString &posterPath)
{
    if (posterPath.isEmpty()) {
        return {};
    }
    // w92 = smallest poster size
    return QUrl(u"https://image.tmdb.org/t/p/w92"_s + posterPath);
}

// TMDB has no anime category; Japanese-language animation is a good proxy.
static bool looksLikeAnime(const QJsonObject &item)
{
    constexpr int animationGenre = 16;
    const bool animation = item.value("genre_ids"_L1).toArray().contains(animationGenre);
    return animation && item.value("original_language"_L1).toString() == "ja"_L1;
}

TmdbClient::TmdbClient(QObject *parent)
    : QObject(parent)
{
    m_network.setAutoDeleteReplies(true);
}

void TmdbClient::get(const QString &path, QUrlQuery query, ReplyCallback callback, const QString &language)
{
    const QString key = Settings::instance()->effectiveTmdbKey();
    if (key.isEmpty()) {
        callback(0, {}, i18n("No TMDB key is set. Add one in Settings."));
        return;
    }

    query.addQueryItem(u"language"_s, language.isEmpty() ? Settings::instance()->requestLanguage() : language);

    QNetworkRequest request;
    request.setHeader(QNetworkRequest::UserAgentHeader, u"Kinoko/1.0"_s);

    // Accept both the v3 API key (query parameter) and the read access token (header).
    static const QRegularExpression shortKeyRe(u"^[0-9a-f]{32}$"_s);
    if (shortKeyRe.match(key).hasMatch()) {
        query.addQueryItem(u"api_key"_s, key);
    } else {
        request.setRawHeader("Authorization", "Bearer " + key.toLatin1());
    }

    QUrl url(u"https://api.themoviedb.org/3"_s + path);
    url.setQuery(query);
    request.setUrl(url);

    QNetworkReply *reply = m_network.get(request);

    connect(reply, &QNetworkReply::finished, this, [reply, callback]() {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QJsonObject json = QJsonDocument::fromJson(reply->readAll()).object();

        QString error;
        if (status == 401) {
            error = i18n("TMDB did not accept the API key.");
        } else if (status == 429) {
            error = i18n("TMDB says we are sending too many requests. Try again in a moment.");
        } else if (status == 0 || (reply->error() != QNetworkReply::NoError && status != 404)) {
            error = i18n("Could not reach TMDB: %1", reply->errorString());
        }
        callback(status, json, error);
    });
}

void TmdbClient::searchAll(bool tv, const QString &title, int year, ListCallback callback)
{
    QUrlQuery query;
    query.addQueryItem(u"query"_s, title);
    if (year > 0) {
        query.addQueryItem(tv ? u"first_air_date_year"_s : u"primary_release_year"_s, QString::number(year));
    }

    get(tv ? u"/search/tv"_s : u"/search/movie"_s, query, [tv, callback](int, const QJsonObject &json, const QString &error) {
        QList<TmdbResult> results;
        const QJsonArray array = json.value("results"_L1).toArray();
        for (const QJsonValue &value : array) {
            const QJsonObject item = value.toObject();
            const QString date = item.value(tv ? "first_air_date"_L1 : "release_date"_L1).toString();
            results.append(TmdbResult{
                .id = item.value("id"_L1).toInt(-1),
                .title = item.value(tv ? "name"_L1 : "title"_L1).toString(),
                .year = date.size() >= 4 ? QStringView(date).left(4).toInt() : -1,
                .overview = item.value("overview"_L1).toString(),
                .posterPath = item.value("poster_path"_L1).toString(),
                .isAnime = looksLikeAnime(item),
            });
        }
        callback(results, error);
    });
}

void TmdbClient::search(bool tv, const QString &title, int year, SearchCallback callback)
{
    searchAll(tv, title, year, [this, tv, title, year, callback](const QList<TmdbResult> &results, const QString &error) {
        if (!error.isEmpty()) {
            callback(std::nullopt, error);
        } else if (!results.isEmpty()) {
            callback(results.first(), {});
        } else if (year > 0) {
            // years in file names are sometimes wrong
            search(tv, title, -1, callback);
        } else {
            callback(std::nullopt, {});
        }
    });
}

void TmdbClient::searchMovie(const QString &title, int year, SearchCallback callback)
{
    search(false, title, year, std::move(callback));
}

void TmdbClient::searchTv(const QString &title, int year, SearchCallback callback)
{
    search(true, title, year, std::move(callback));
}

void TmdbClient::seasons(int tvId, SeasonsCallback callback)
{
    get(u"/tv/%1"_s.arg(tvId), {}, [callback](int, const QJsonObject &json, const QString &error) {
        QList<TmdbSeason> seasons;
        const QJsonArray array = json.value("seasons"_L1).toArray();
        for (const QJsonValue &value : array) {
            const QJsonObject season = value.toObject();
            const int number = season.value("season_number"_L1).toInt(-1);
            if (number > 0) {
                seasons.append({number, season.value("episode_count"_L1).toInt()});
            }
        }
        std::ranges::sort(seasons, {}, &TmdbSeason::number);
        callback(seasons, error);
    });
}

void TmdbClient::seasonEpisodes(int tvId, int season, const QString &language, EpisodesCallback callback)
{
    get(u"/tv/%1/season/%2"_s.arg(tvId).arg(season), {}, [callback](int, const QJsonObject &json, const QString &error) {
        QList<TmdbEpisode> episodes;
        const QJsonArray array = json.value("episodes"_L1).toArray();
        for (const QJsonValue &value : array) {
            const QJsonObject episode = value.toObject();
            episodes.append({episode.value("episode_number"_L1).toInt(-1), episode.value("name"_L1).toString()});
        }
        QList<std::pair<int, QString>> names;
        for (const TmdbEpisode &episode : std::as_const(episodes)) {
            names.append({episode.number, episode.title});
        }
        const QList<bool> placeholders = Titles::placeholderFlags(names);
        for (qsizetype i = 0; i < episodes.size(); ++i) {
            episodes[i].placeholder = placeholders.at(i);
        }
        callback(episodes, error);
    }, language);
}

void TmdbClient::titleInfo(bool tv, int id, TitleInfoCallback callback)
{
    QUrlQuery query;
    query.addQueryItem(u"append_to_response"_s, u"translations"_s);
    get(tv ? u"/tv/%1"_s.arg(id) : u"/movie/%1"_s.arg(id), query, [tv, callback](int, const QJsonObject &json, const QString &error) {
        const auto titleKey = tv ? "name"_L1 : "title"_L1;
        TitleInfo info{
            .originalTitle = json.value(tv ? "original_name"_L1 : "original_title"_L1).toString(),
            .originalLanguage = json.value("original_language"_L1).toString(),
            .translations = {},
        };
        const QJsonArray translations = json.value("translations"_L1).toObject().value("translations"_L1).toArray();
        for (const QJsonValue &value : translations) {
            const QJsonObject t = value.toObject();
            info.translations.append({
                t.value("iso_639_1"_L1).toString() + u'-' + t.value("iso_3166_1"_L1).toString(),
                t.value("data"_L1).toObject().value(titleKey).toString().trimmed(),
            });
        }
        callback(info, error);
    });
}
