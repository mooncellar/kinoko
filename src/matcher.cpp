// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#include "matcher.h"

#include "settings.h"
#include "titles.h"

#include <algorithm>
#include <memory>

using namespace Qt::Literals::StringLiterals;

Matcher::Matcher(QObject *parent)
    : QObject(parent)
{
    connect(Settings::instance(), &Settings::titlesChanged, this, &Matcher::refreshTitles);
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
    return m_pending > 0 || m_refreshing > 0;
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

        const FileListModel::Match match{
            .state = FileListModel::Matched,
            .tmdbId = result->id,
            .title = result->title,
            .year = result->year,
            .isAnime = result->isAnime,
            .tv = tv,
        };
        // done only once the title is final, so Rename stays off until then
        applyMatch({path, parsed}, match, [this]() {
            fileDone(true);
        });
    });
}

void Matcher::applyMatch(const FileListModel::MatchRequest &request, const FileListModel::Match &match, const Done &done)
{
    const ParsedName parsed = request.parsed;
    const QString path = request.path;
    const Done finish = done ? done : [] { };

    m_model->setMatch(path, match);

    localTitle(match, [this, path, parsed, match, finish](const QString &title) {
        FileListModel::Match withTitle = match;
        if (!title.isEmpty()) {
            withTitle.title = title;
        }
        if (m_model) {
            m_model->setMatch(path, withTitle);
        }

        auto setEpisode = [this, path, withTitle, finish](int season, int episode, const QString &episodeTitle) {
            FileListModel::Match complete = withTitle;
            complete.season = season;
            complete.episode = episode;
            complete.episodeTitle = episodeTitle;
            if (m_model) {
                m_model->setMatch(path, complete);
            }
            finish();
        };
        const QString language = episodeLanguage(match.tmdbId);

        if (!match.tv || !m_model) {
            finish();
        } else if (parsed.season >= 0 && parsed.episode >= 0) {
            episodeTitle(match.tmdbId, parsed.season, parsed.episode, language, [setEpisode](const QString &episodeTitle) {
                setEpisode(-1, -1, episodeTitle); // the file's own numbers are right
            });
        } else if (parsed.absoluteEpisode >= 0) {
            const int tvId = match.tmdbId;
            episodeForAbsoluteNumber(tvId, parsed.absoluteEpisode, language, [this, tvId, language, setEpisode, finish](int season, int episode) {
                if (season < 0) {
                    finish();
                    return;
                }
                episodeTitle(tvId, season, episode, language, [setEpisode, season, episode](const QString &episodeTitle) {
                    setEpisode(season, episode, episodeTitle);
                });
            });
        } else {
            finish();
        }
    });
}

void Matcher::refreshTitles()
{
    if (!m_model) {
        return;
    }
    const auto files = m_model->matchedFiles();
    if (files.isEmpty()) {
        return;
    }
    const bool wasRunning = running();
    m_refreshing += static_cast<int>(files.size());
    if (!wasRunning) {
        Q_EMIT runningChanged();
    }
    for (const auto &[request, match] : files) {
        applyMatch(request, match, [this]() {
            if (--m_refreshing == 0 && !running()) {
                Q_EMIT runningChanged();
            }
        });
    }
}

void Matcher::localTitle(const FileListModel::Match &match, const TitleCallback &callback)
{
    const bool tv = match.tv;
    const int id = match.tmdbId;
    const bool anime = match.isAnime;

    withTitleInfo(tv, id, [this, tv, id, anime, callback]() {
        const TitleInfo info = m_titleInfo.value((tv ? u"tv|"_s : u"movie|"_s) + QString::number(id));
        const QString fromTmdb = Titles::pick(info, Settings::instance()->effectiveTitleLanguage());
        const Settings::AnimeTitles style = Settings::instance()->animeTitles();

        if (!anime || style == Settings::SameAsOtherTitles) {
            callback(fromTmdb);
            return;
        }

        // The Japanese title finds the right show on AniList most reliably.
        const QString search = info.originalLanguage == "ja"_L1 ? info.originalTitle : Titles::pick(info, u"en-US"_s);
        if (search.isEmpty()) {
            callback(fromTmdb);
            return;
        }
        AniListClient::instance()->find(search, [this, style, fromTmdb, callback](const std::optional<AniListClient::Anime> &found, const QString &error) {
            if (!error.isEmpty()) {
                reportError(error);
            }
            QString title;
            if (found) {
                switch (style) {
                case Settings::English:
                    title = found->english.isEmpty() ? found->romaji : found->english;
                    break;
                case Settings::Native:
                    title = found->native;
                    break;
                default:
                    title = found->romaji;
                    break;
                }
            }
            callback(title.isEmpty() ? fromTmdb : title);
        });
    });
}

QString Matcher::episodeLanguage(int tvId) const
{
    const QString wanted = Settings::instance()->effectiveTitleLanguage();
    if (wanted != Titles::original) {
        return wanted;
    }
    const QString original = m_titleInfo.value(u"tv|"_s + QString::number(tvId)).originalLanguage;
    return original.isEmpty() ? Settings::instance()->requestLanguage() : original;
}

void Matcher::episodeTitle(int tvId, int season, int episode, const QString &language, const TitleCallback &callback)
{
    auto find = [this, tvId, season, episode](const QString &lang) -> std::optional<TmdbEpisode> {
        const QList<TmdbEpisode> episodes = m_episodes.value(episodesKey(tvId, season, lang));
        const auto it = std::ranges::find(episodes, episode, &TmdbEpisode::number);
        return it == episodes.end() ? std::nullopt : std::optional(*it);
    };

    withSeasonEpisodes(tvId, season, language, [this, tvId, season, language, find, callback]() {
        const std::optional<TmdbEpisode> local = find(language);
        if (!local) {
            callback({}); // the show exists, but not this episode
            return;
        }
        if (!local->placeholder || language.startsWith("en"_L1)) {
            callback(local->title);
            return;
        }
        // no translation: English beats "Episodio 5"
        const QString english = u"en-US"_s;
        withSeasonEpisodes(tvId, season, english, [local, english, find, callback]() {
            const std::optional<TmdbEpisode> fallback = find(english);
            const bool useEnglish = fallback && !fallback->placeholder && !fallback->title.isEmpty();
            callback(useEnglish ? fallback->title : local->title);
        });
    });
}

void Matcher::whenFetched(const QString &key, bool cached, const std::function<void(const Done &finish)> &fetch, const Done &then)
{
    if (cached) {
        then();
        return;
    }
    auto &waiting = m_inFlight[key];
    waiting.append(then);
    if (waiting.size() > 1) {
        return; // already being fetched
    }
    fetch([this, key]() {
        const auto callbacks = m_inFlight.take(key);
        for (const auto &callback : callbacks) {
            callback();
        }
    });
}

void Matcher::withTitleInfo(bool tv, int id, const Done &then)
{
    const QString key = (tv ? u"tv|"_s : u"movie|"_s) + QString::number(id);
    whenFetched(u"info|"_s + key, m_titleInfo.contains(key), [this, tv, id, key](const Done &finish) {
        m_tmdb.titleInfo(tv, id, [this, key, finish](const TitleInfo &info, const QString &error) {
            if (!error.isEmpty()) {
                reportError(error);
            } else {
                m_titleInfo.insert(key, info);
            }
            finish();
        });
    }, then);
}

void Matcher::withSeasons(int tvId, const Done &then)
{
    whenFetched(u"seasons|"_s + QString::number(tvId), m_seasons.contains(tvId), [this, tvId](const Done &finish) {
        m_tmdb.seasons(tvId, [this, tvId, finish](const QList<TmdbSeason> &seasons, const QString &error) {
            if (!error.isEmpty()) {
                reportError(error);
            }
            m_seasons.insert(tvId, seasons);
            finish();
        });
    }, then);
}

QString Matcher::episodesKey(int tvId, int season, const QString &language)
{
    return u"%1|%2|%3"_s.arg(tvId).arg(season).arg(language);
}

void Matcher::withSeasonEpisodes(int tvId, int season, const QString &language, const Done &then)
{
    const QString key = episodesKey(tvId, season, language);
    whenFetched(u"episodes|"_s + key, m_episodes.contains(key), [this, tvId, season, language, key](const Done &finish) {
        m_tmdb.seasonEpisodes(tvId, season, language, [this, key, finish](const QList<TmdbEpisode> &episodes, const QString &error) {
            if (!error.isEmpty()) {
                reportError(error);
            }
            m_episodes.insert(key, episodes);
            finish();
        });
    }, then);
}

void Matcher::episodeForAbsoluteNumber(int tvId, int absolute, const QString &language, const EpisodeCallback &callback)
{
    withSeasons(tvId, [this, tvId, absolute, language, callback]() {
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
            callback(-1, -1); // TMDB doesn't have that many episodes: keep the absolute number
            return;
        }

        const int index = remaining - 1; // position within the season
        withSeasonEpisodes(tvId, season, language, [this, tvId, season, index, language, callback]() {
            const QList<TmdbEpisode> episodes = m_episodes.value(episodesKey(tvId, season, language));
            // some shows keep counting across seasons
            callback(season, index < episodes.size() ? episodes.at(index).number : index + 1);
        });
    });
}

void Matcher::useMatch(const QString &path, bool tv, int tmdbId, const QString &title, int year, bool isAnime, bool alsoForSameTitle)
{
    if (!m_model) {
        return;
    }

    const FileListModel::Match match{.state = FileListModel::Matched, .tmdbId = tmdbId, .title = title, .year = year, .isAnime = isAnime, .tv = tv};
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
