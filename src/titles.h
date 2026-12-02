// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#pragma once

#include <QList>
#include <QString>

/// One entry of TMDB's /movie/{id}/translations or /tv/{id}/translations.
struct TitleTranslation {
    QString code; // "es-ES"
    QString title; // empty when only the plot summary was translated
};

/// What's needed to choose a title in any language.
struct TitleInfo {
    QString originalTitle;
    QString originalLanguage; // "ja"
    QList<TitleTranslation> translations;
};

namespace Titles
{
/// "original", or a TMDB language code like "es-ES".
inline constexpr QLatin1StringView original{"original"};

/**
 * The title in @p language. Falls back to the same language from another
 * country (es-MX for es-ES), then English, then the original title.
 */
QString pick(const TitleInfo &info, const QString &language);

/**
 * TMDB fills untranslated episode names with "Episode 5", "Episodio 5",
 * "5. Atala"... Those are recognised because the whole season shares them,
 * apart from the number. Returns one flag per name.
 */
QList<bool> placeholderFlags(const QList<std::pair<int, QString>> &episodes);
}
