// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#pragma once

#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QQueue>
#include <QStringList>
#include <QTimer>

#include <functional>
#include <optional>

/**
 * Alternative titles from AniList ("Sousou no Frieren" -> "Frieren: Beyond
 * Journey's End"), used when TMDB doesn't know a fansub title.
 *
 * No key needed, but rate limited: requests are queued and spaced out, and
 * answers are cached for the session.
 */
class AniListClient : public QObject
{
    Q_OBJECT

public:
    explicit AniListClient(QObject *parent = nullptr);

    /// Shared, so there's a single request queue.
    static AniListClient *instance();

    struct Anime {
        QString english; // often missing
        QString romaji;
        QString native;
        QStringList synonyms;
    };

    /// English, romaji and a few synonyms of the best match; empty if unknown.
    using TitlesCallback = std::function<void(const QStringList &titles, const QString &error)>;
    void alternativeTitles(const QString &title, TitlesCallback callback);

    /// The best match for @p search; nullopt if AniList knows none.
    using AnimeCallback = std::function<void(const std::optional<Anime> &anime, const QString &error)>;
    void find(const QString &search, AnimeCallback callback);

private:
    struct Request {
        QString title;
        AnimeCallback callback;
    };

    void sendNext();
    void send(const Request &request);

    QNetworkAccessManager m_network;
    QQueue<Request> m_queue;
    QTimer m_pause; // the gap between two requests
    QHash<QString, std::optional<Anime>> m_cache;
};
