// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#include "tmdbsearch.h"

#include <KLocalizedString>

#include <memory>

#include "anilistclient.h"

using namespace Qt::Literals::StringLiterals;

TmdbSearch::TmdbSearch(QObject *parent)
    : QObject(parent)
{
}

QVariantList TmdbSearch::results() const
{
    return m_results;
}

bool TmdbSearch::busy() const
{
    return m_busy;
}

QString TmdbSearch::errorText() const
{
    return m_errorText;
}

QString TmdbSearch::suggestionText() const
{
    return m_suggestionText;
}

namespace
{
using Attempt = std::function<void(const std::function<void(const QList<TmdbResult> &, bool tv, const QString &note, const QString &error)> &done)>;
}

void TmdbSearch::search(const QString &query, bool tv)
{
    const QString trimmed = query.simplified();
    if (trimmed.isEmpty()) {
        clear();
        return;
    }

    // only the latest search counts
    const int searchId = ++m_searchId;
    m_busy = true;
    Q_EMIT busyChanged();

    auto finish = [this, searchId](const QList<TmdbResult> &results, bool resultsTv, const QString &note, const QString &error) {
        if (searchId != m_searchId) {
            return;
        }
        m_results.clear();
        for (const TmdbResult &result : results) {
            m_results.append(QVariantMap{
                {u"tmdbId"_s, result.id},
                {u"title"_s, result.title},
                {u"year"_s, result.year},
                {u"overview"_s, result.overview},
                {u"posterUrl"_s, posterUrl(result.posterPath)},
                {u"isAnime"_s, result.isAnime},
                {u"tv"_s, resultsTv},
            });
        }
        m_errorText = error;
        m_suggestionText = note;
        m_busy = false;
        Q_EMIT resultsChanged();
        Q_EMIT busyChanged();
    };

    QList<Attempt> attempts;
    attempts.append([this, tv, trimmed](const auto &done) {
        m_tmdb.searchAll(tv, trimmed, -1, [done, tv](const QList<TmdbResult> &results, const QString &error) {
            done(results, tv, QString(), error);
        });
    });
    attempts.append([this, tv, trimmed](const auto &done) {
        AniListClient::instance()->alternativeTitles(trimmed, [this, tv, done](const QStringList &titles, const QString &) {
            auto tryTitle = std::make_shared<std::function<void(qsizetype)>>();
            *tryTitle = [this, tv, titles, done, tryTitle](qsizetype i) {
                if (i >= titles.size()) {
                    done({}, tv, QString(), QString());
                    *tryTitle = nullptr;
                    return;
                }
                const QString title = titles.at(i);
                m_tmdb.searchAll(tv, title, -1, [tv, title, done, tryTitle, i](QList<TmdbResult> results, const QString &error) {
                    if (results.isEmpty() && error.isEmpty()) {
                        (*tryTitle)(i + 1);
                        return;
                    }
                    for (TmdbResult &result : results) {
                        result.isAnime = true; // AniList only knows anime
                    }
                    done(results, tv, i18n("No exact match. Suggestions using the name “%1” from AniList:", title), error);
                    *tryTitle = nullptr;
                });
            };
            (*tryTitle)(0);
        });
    });
    const QStringList words = trimmed.split(u' ');
    for (qsizetype count = words.size() - 1; count >= 1 && count >= words.size() - 3; --count) {
        const QString shorter = words.first(count).join(u' ');
        if (shorter.size() < 3) {
            break; // too short to mean anything
        }
        attempts.append([this, tv, shorter](const auto &done) {
            m_tmdb.searchAll(tv, shorter, -1, [done, tv, shorter](const QList<TmdbResult> &results, const QString &error) {
                done(results, tv, i18n("No exact match. Suggestions for “%1”:", shorter), error);
            });
        });
    }
    attempts.append([this, tv, trimmed](const auto &done) {
        m_tmdb.searchAll(!tv, trimmed, -1, [done, tv](const QList<TmdbResult> &results, const QString &error) {
            done(results, !tv, tv ? i18n("No show found. Did you mean one of these movies?") : i18n("No movie found. Did you mean one of these shows?"), error);
        });
    });

    auto runFrom = std::make_shared<std::function<void(qsizetype)>>();
    *runFrom = [this, searchId, attempts, finish, runFrom, tv](qsizetype i) {
        if (searchId != m_searchId || i >= attempts.size()) {
            if (searchId == m_searchId) {
                finish({}, tv, QString(), QString()); // nothing anywhere
            }
            *runFrom = nullptr;
            return;
        }
        attempts.at(i)([finish, runFrom, i](const QList<TmdbResult> &results, bool resultsTv, const QString &note, const QString &error) {
            if (!results.isEmpty() || !error.isEmpty()) {
                finish(results, resultsTv, note, error);
                *runFrom = nullptr;
            } else {
                (*runFrom)(i + 1);
            }
        });
    };
    (*runFrom)(0);
}

void TmdbSearch::clear()
{
    ++m_searchId;
    m_results.clear();
    m_errorText.clear();
    m_suggestionText.clear();
    m_busy = false;
    Q_EMIT resultsChanged();
    Q_EMIT busyChanged();
}
