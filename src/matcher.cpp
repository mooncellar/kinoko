// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#include "matcher.h"

#include <algorithm>
#include <memory>

using namespace Qt::Literals::StringLiterals;

Matcher::Matcher(QObject *parent)
    : QObject(parent)
{
}

FileListModel *Matcher::model() const
{
    return m_model;
}

void Matcher::setModel(FileListModel *model)
{
    if (m_model != model) {
        m_model = model;
        Q_EMIT modelChanged();
    }
}

bool Matcher::running() const
{
    return m_pending > 0;
}

void Matcher::matchAll()
{
    if (!m_model || running()) {
        return;
    }

    const QList<FileListModel::MatchRequest> requests = m_model->unmatchedFiles();
    if (requests.isEmpty()) {
        return;
    }

    m_pending = static_cast<int>(requests.size());
    m_total = m_pending;
    m_matched = 0;
    m_errorReported = false;
    // retry searches that found nothing last time
    m_searchCache.removeIf([](const auto &it) {
        return !it.value().has_value();
    });
    Q_EMIT runningChanged();

    for (const auto &request : requests) {
        m_model->setMatch(request.path, {.state = FileListModel::Searching});
        matchFile(request);
    }
}

void Matcher::matchFile(const FileListModel::MatchRequest &request)
{
    const ParsedName &parsed = request.parsed;
    if (parsed.title.isEmpty()) {
        m_model->setMatch(request.path, {.state = FileListModel::NotFound});
        fileDone(false);
        return;
    }

    const bool tv = parsed.isEpisode();
    const QString path = request.path;

    // AniList fallback only for anime-style names
    lookUpShowOrMovie(tv, parsed.title, parsed.year, parsed.looksLikeAnime(), [this, path, parsed, tv](std::optional<TmdbResult> result, const QString &error) {
        if (!error.isEmpty()) {
            reportError(error);
            m_model->setMatch(path, {.state = FileListModel::Failed});
            fileDone(false);
            return;
        }
        if (!result) {
            m_model->setMatch(path, {.state = FileListModel::NotFound});
            fileDone(false);
            return;
        }

        applyMatch({path, parsed},
                   {.state = FileListModel::Matched, .tmdbId = result->id, .title = result->title, .year = result->year, .isAnime = result->isAnime});
        Q_UNUSED(tv)
        fileDone(true);
    });
}

void Matcher::applyMatch(const FileListModel::MatchRequest &request, const FileListModel::Match &match)
{
    const ParsedName &parsed = request.parsed;
    const QString path = request.path;

    m_model->setMatch(path, match);

    if (parsed.season >= 0 && parsed.episode >= 0) {
        m_tmdb.episodeTitle(match.tmdbId, parsed.season, parsed.episode, [this, path, withEpisode = match](const QString &episodeTitle, const QString &error) mutable {
            if (!error.isEmpty()) {
                reportError(error);
            }
            withEpisode.episodeTitle = episodeTitle;
            if (m_model) {
                m_model->setMatch(path, withEpisode);
            }
        });
        return;
    }

    if (parsed.absoluteEpisode >= 0) {
        episodeForAbsoluteNumber(match.tmdbId, parsed.absoluteEpisode, [this, path, withEpisode = match](int season, int episode, const QString &episodeTitle) mutable {
            withEpisode.season = season;
            withEpisode.episode = episode;
            withEpisode.episodeTitle = episodeTitle;
            if (m_model) {
                m_model->setMatch(path, withEpisode);
            }
        });
    }
}

void Matcher::withSeasons(int tvId, const std::function<void()> &then)
{
    if (m_seasons.contains(tvId)) {
        then();
        return;
    }
    auto &waiting = m_seasonsWaiting[tvId];
    waiting.append(then);
    if (waiting.size() > 1) {
        return; // already being fetched
    }
    m_tmdb.seasons(tvId, [this, tvId](const QList<TmdbSeason> &seasons, const QString &error) {
        if (!error.isEmpty()) {
            reportError(error);
        }
        m_seasons.insert(tvId, seasons);
        const auto callbacks = m_seasonsWaiting.take(tvId);
        for (const auto &callback : callbacks) {
            callback();
        }
    });
}

void Matcher::withSeasonEpisodes(int tvId, int season, const std::function<void()> &then)
{
    const QString key = u"%1|%2"_s.arg(tvId).arg(season);
    if (m_episodes.contains(key)) {
        then();
        return;
    }
    auto &waiting = m_episodesWaiting[key];
    waiting.append(then);
    if (waiting.size() > 1) {
        return;
    }
    m_tmdb.seasonEpisodes(tvId, season, [this, key](const QList<TmdbEpisode> &episodes, const QString &error) {
        if (!error.isEmpty()) {
            reportError(error);
        }
        m_episodes.insert(key, episodes);
        const auto callbacks = m_episodesWaiting.take(key);
        for (const auto &callback : callbacks) {
            callback();
        }
    });
}

void Matcher::episodeForAbsoluteNumber(int tvId, int absolute, const EpisodeCallback &callback)
{
    withSeasons(tvId, [this, tvId, absolute, callback]() {
        // e.g. 28 episodes in season 1 -> episode 30 is S02, 2nd episode
        int remaining = absolute;
        int season = -1;
        for (const TmdbSeason &s : m_seasons.value(tvId)) {
            if (remaining <= s.episodeCount) {
                season = s.number;
                break;
            }
            remaining -= s.episodeCount;
        }
        if (season < 0 || remaining < 1) {
            return; // TMDB doesn't have that many episodes: keep the absolute number
        }

        const int index = remaining - 1; // position within the season
        withSeasonEpisodes(tvId, season, [this, tvId, season, index, callback]() {
            const QList<TmdbEpisode> episodes = m_episodes.value(u"%1|%2"_s.arg(tvId).arg(season));
            if (index < episodes.size()) {
                // some shows keep counting across seasons
                callback(season, episodes.at(index).number, episodes.at(index).title);
            } else {
                callback(season, index + 1, QString());
            }
        });
    });
}

void Matcher::useMatch(const QString &path, bool tv, int tmdbId, const QString &title, int year, bool isAnime, bool alsoForSameTitle)
{
    if (!m_model) {
        return;
    }

    const FileListModel::Match match{.state = FileListModel::Matched, .tmdbId = tmdbId, .title = title, .year = year, .isAnime = isAnime};
    const TmdbResult remembered{.id = tmdbId, .title = title, .year = year, .isAnime = isAnime};

    const QList<FileListModel::MatchRequest> files = m_model->allFiles();
    const auto picked = std::ranges::find(files, path, &FileListModel::MatchRequest::path);
    if (picked == files.end()) {
        return;
    }
    const QString guessedTitle = picked->parsed.title.toLower();

    m_errorReported = false;
    for (const auto &file : files) {
        const bool sameShow = alsoForSameTitle && !guessedTitle.isEmpty() && file.parsed.title.toLower() == guessedTitle && file.parsed.isEpisode() == tv;
        if (file.path == path || sameShow) {
            applyMatch(file, match);
            m_searchCache.insert(cacheKey(tv, file.parsed.title, file.parsed.year), remembered);
        }
    }
}

QString Matcher::cacheKey(bool tv, const QString &title, int year)
{
    return (tv ? u"tv|"_s : u"movie|"_s) + title.toLower() + u'|' + QString::number(year);
}

void Matcher::lookUpShowOrMovie(bool tv, const QString &title, int year, bool askAniList, const TmdbClient::SearchCallback &callback)
{
    const QString key = cacheKey(tv, title, year);

    if (const auto it = m_searchCache.constFind(key); it != m_searchCache.cend()) {
        callback(it.value(), {});
        return;
    }

    auto &waiting = m_waiting[key];
    waiting.append(callback);
    if (waiting.size() > 1) {
        return;
    }

    auto onResult = [this, key](std::optional<TmdbResult> result, const QString &error) {
        if (error.isEmpty()) {
            m_searchCache.insert(key, result);
        }
        const auto callbacks = m_waiting.take(key);
        for (const auto &cb : callbacks) {
            cb(result, error);
        }
    };

    auto onTmdbResult = [this, tv, title, askAniList, onResult](std::optional<TmdbResult> result, const QString &error) {
        if (result || !error.isEmpty() || !askAniList) {
            onResult(result, error);
        } else {
            searchWithAniList(tv, title, onResult);
        }
    };

    if (tv) {
        m_tmdb.searchTv(title, year, onTmdbResult);
    } else {
        m_tmdb.searchMovie(title, year, onTmdbResult);
    }
}

void Matcher::searchWithAniList(bool tv, const QString &title, const TmdbClient::SearchCallback &callback)
{
    AniListClient::instance()->alternativeTitles(title, [this, tv, callback](const QStringList &titles, const QString &error) {
        if (!error.isEmpty()) {
            reportError(error);
        }

        auto tryNext = std::make_shared<std::function<void(qsizetype)>>();
        *tryNext = [this, tv, titles, callback, tryNext](qsizetype i) {
            if (i >= titles.size()) {
                callback(std::nullopt, {});
                *tryNext = nullptr; // break the reference cycle
                return;
            }
            auto onFound = [callback, tryNext, i](std::optional<TmdbResult> result, const QString &error) {
                if (result) {
                    result->isAnime = true; // AniList only knows anime
                    callback(result, {});
                    *tryNext = nullptr;
                } else if (!error.isEmpty()) {
                    callback(std::nullopt, error);
                    *tryNext = nullptr;
                } else {
                    (*tryNext)(i + 1);
                }
            };
            if (tv) {
                m_tmdb.searchTv(titles.at(i), -1, onFound);
            } else {
                m_tmdb.searchMovie(titles.at(i), -1, onFound);
            }
        };
        (*tryNext)(0);
    });
}

void Matcher::fileDone(bool matched)
{
    if (matched) {
        ++m_matched;
    }
    if (--m_pending == 0) {
        Q_EMIT runningChanged();
        Q_EMIT finished(m_matched, m_total);
    }
}

void Matcher::reportError(const QString &message)
{
    if (!m_errorReported) {
        m_errorReported = true;
        Q_EMIT errorOccurred(message);
    }
}
