// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#include "nameformatter.h"

#include <QRegularExpression>
#include <QStringList>

using namespace Qt::Literals::StringLiterals;

namespace
{
QString number(int value, int digits = 1)
{
    return value < 0 ? QString() : u"%1"_s.arg(value, digits, 10, QChar(u'0'));
}
}

QString NameFormatter::sanitize(const QString &text)
{
    QString result = text;
    // "Title: Subtitle" reads best as "Title - Subtitle".
    result.replace(u": "_s, u" - "_s);
    // Characters that are forbidden on Windows or SMB shares, or are folder separators.
    static const QRegularExpression replaceWithDash(u"[:/\\\\|]"_s);
    result.replace(replaceWithDash, u"-"_s);
    static const QRegularExpression remove(u"[?*\"<>\\x00-\\x1f]"_s);
    result.remove(remove);
    result = result.simplified();
    // Windows doesn't allow names ending in a dot.
    while (result.endsWith(u'.')) {
        result.chop(1);
    }
    return result.trimmed();
}

QString NameFormatter::format(const QString &pattern, const NameInfo &info)
{
    QString episodeCode = number(info.episode, 2);
    if (info.lastEpisode >= 0 && !episodeCode.isEmpty()) {
        episodeCode += u"-E"_s + number(info.lastEpisode, 2);
    }

    // Longest names first, so "{s00}" isn't mistaken for "{s}".
    const std::pair<QString, QString> values[] = {
        {u"{n}"_s, sanitize(info.title)},
        {u"{y}"_s, number(info.year)},
        {u"{s00}"_s, number(info.season, 2)},
        {u"{s}"_s, number(info.season)},
        {u"{e00}"_s, episodeCode},
        {u"{e}"_s, number(info.episode)},
        {u"{a00}"_s, number(info.absoluteEpisode, 2)},
        {u"{a}"_s, number(info.absoluteEpisode)},
        {u"{t}"_s, sanitize(info.episodeTitle)},
    };

    // Fill in each folder level on its own, so the clean-up below can't
    // glue two levels together.
    QStringList parts;
    const QStringList levels = pattern.split(u'/');
    for (const QString &level : levels) {
        QString part = level;
        for (const auto &[placeholder, value] : values) {
            part.replace(placeholder, value);
        }

        // Tidy up after missing values: "Movie ()" -> "Movie", "Show - S01E02 - " -> "Show - S01E02".
        static const QRegularExpression emptyBrackets(u"\\(\\s*\\)|\\[\\s*\\]"_s);
        part.remove(emptyBrackets);
        static const QRegularExpression doubleDash(u"\\s-(\\s+-)+\\s"_s);
        part.replace(doubleDash, u" - "_s);
        static const QRegularExpression danglingDash(u"^[\\s-]+|[\\s-]+$"_s);
        part.remove(danglingDash);
        part = part.simplified();
        while (part.endsWith(u'.')) {
            part.chop(1); // also turns ".." into "", see below
        }

        if (!part.isEmpty()) {
            parts.append(part);
        }
    }
    return parts.join(u'/');
}

QString NameFormatter::newRelativePath(const NameInfo &info, const NamePatterns &patterns)
{
    if (info.title.trimmed().isEmpty()) {
        return {};
    }

    QString pattern;
    if (info.season >= 0 && info.episode >= 0) {
        pattern = patterns.episode;
    } else if (info.absoluteEpisode >= 0) {
        pattern = patterns.absolute;
    } else {
        pattern = patterns.movie;
    }

    const QString path = format(pattern, info);
    if (path.isEmpty()) {
        return {};
    }
    return info.extension.isEmpty() ? path : path + u'.' + info.extension;
}
