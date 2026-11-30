// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#pragma once

#include <QObject>
#include <QVariantList>
#include <QtQmlIntegration/qqmlintegration.h>

#include "tmdbclient.h"

/// Search for the Change Match dialog.
class TmdbSearch : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    /// One map per result, with the keys tmdbId, title, year, overview,
    /// posterUrl, isAnime, tv.
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY resultsChanged)
    /// Non-empty when the results come from a looser search.
    Q_PROPERTY(QString suggestionText READ suggestionText NOTIFY resultsChanged)

public:
    explicit TmdbSearch(QObject *parent = nullptr);

    QVariantList results() const;
    bool busy() const;
    QString errorText() const;
    QString suggestionText() const;

    /**
     * If the exact search finds nothing, falls back to: AniList's names for
     * the title, then shorter versions of it, then the other type (movie/show).
     */
    Q_INVOKABLE void search(const QString &query, bool tv);
    Q_INVOKABLE void clear();

Q_SIGNALS:
    void resultsChanged();
    void busyChanged();

private:
    TmdbClient m_tmdb;
    QVariantList m_results;
    QString m_errorText;
    QString m_suggestionText;
    int m_searchId = 0; // ignore answers to older searches
    bool m_busy = false;
};
