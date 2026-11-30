// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#include "anilistclient.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>

#include <KLocalizedString>

#include <algorithm>

using namespace Qt::Literals::StringLiterals;

namespace
{
// AniList allows 90 requests/min (less when under load); stay well below.
constexpr int pauseMs = 2500;

const auto query = uR"(query ($search: String) {
  Page(perPage: 1) {
    media(search: $search, type: ANIME) {
      title { english romaji }
      synonyms
    }
  }
})"_s;
}

AniListClient::AniListClient(QObject *parent)
    : QObject(parent)
{
    m_pause.setSingleShot(true);
    m_pause.setInterval(pauseMs);
    connect(&m_pause, &QTimer::timeout, this, &AniListClient::sendNext);
}

AniListClient *AniListClient::instance()
{
    static AniListClient client;
    return &client;
}

void AniListClient::alternativeTitles(const QString &title, TitlesCallback callback)
{
    const QString key = title.toLower();
    if (const auto it = m_cache.constFind(key); it != m_cache.cend()) {
        callback(it.value(), {});
        return;
    }

    m_queue.enqueue({title, std::move(callback)});
    if (!m_pause.isActive() && m_queue.size() == 1) {
        sendNext();
    }
}

void AniListClient::sendNext()
{
    if (m_queue.isEmpty()) {
        return;
    }
    const Request request = m_queue.dequeue();

    if (const auto it = m_cache.constFind(request.title.toLower()); it != m_cache.cend()) {
        request.callback(it.value(), {});
        sendNext();
        return;
    }

    send(request);
    m_pause.start(); // the next request waits
}

void AniListClient::send(const Request &request)
{
    QNetworkRequest httpRequest(QUrl(u"https://graphql.anilist.co"_s));
    httpRequest.setHeader(QNetworkRequest::ContentTypeHeader, u"application/json"_s);
    httpRequest.setRawHeader("Accept", "application/json");
    httpRequest.setHeader(QNetworkRequest::UserAgentHeader, u"Kinoko/1.0"_s);

    const QJsonObject body{
        {"query"_L1, query},
        {"variables"_L1, QJsonObject{{"search"_L1, request.title}}},
    };

    QNetworkReply *reply = m_network.post(httpRequest, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, request]() {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        if (status == 429) {
            // rate limited: wait as told, then retry
            const int waitSeconds = std::clamp(reply->rawHeader("Retry-After").toInt(), 5, 120);
            m_pause.start(waitSeconds * 1000);
            m_queue.prepend(request);
            return;
        }

        const QJsonObject json = QJsonDocument::fromJson(reply->readAll()).object();
        const QJsonArray media = json.value("data"_L1).toObject().value("Page"_L1).toObject().value("media"_L1).toArray();

        // 404 just means no results
        if (reply->error() != QNetworkReply::NoError && status != 404) {
            request.callback({}, i18n("Could not reach AniList: %1", reply->errorString()));
            return;
        }

        QStringList titles;
        if (!media.isEmpty()) {
            const QJsonObject best = media.first().toObject();
            const QJsonObject title = best.value("title"_L1).toObject();
            titles << title.value("english"_L1).toString() << title.value("romaji"_L1).toString();
            const QJsonArray synonyms = best.value("synonyms"_L1).toArray();
            for (qsizetype i = 0; i < synonyms.size() && i < 3; ++i) {
                titles << synonyms.at(i).toString();
            }
            titles.removeAll(QString());
            titles.removeDuplicates();
        }
        m_cache.insert(request.title.toLower(), titles);
        request.callback(titles, {});
    });
}
