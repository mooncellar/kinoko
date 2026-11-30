// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#pragma once

#include <QString>

/// Everything that can go into a new file name. Unknown numbers are -1.
struct NameInfo {
    QString title = {};
    int year = -1;
    int season = -1;
    int episode = -1;
    int lastEpisode = -1;
    int absoluteEpisode = -1;
    QString episodeTitle = {};
    QString extension = {}; // without the dot, e.g. "mkv"
};

struct NamePatterns {
    QString movie;
    QString episode; // TV with season and episode numbers
    QString absolute; // anime with only an absolute episode number
};

/**
 * Builds new names from patterns like "{n} ({y})/Season {s00}/{n} - S{s00}E{e00} - {t}".
 * A "/" in a pattern makes a folder.
 *
 * Placeholders:
 *   {n}   title              {y}   year
 *   {s}   season (1)         {s00} season, two digits (01)
 *   {e}   episode (2)        {e00} episode, two digits (02, or 09-E10 for double episodes)
 *   {a}   absolute episode   {a00} absolute episode, at least two digits
 *   {t}   episode title
 *
 */
namespace NameFormatter
{
/// Fills in a pattern. Missing values are left out, together with the
/// " - " or "()" around them. Empty folders and "." or ".." are dropped, so
/// the result can never point outside the folder it is used in.
QString format(const QString &pattern, const NameInfo &info);

/// Makes text safe to use in a file name on Linux, Windows and network shares.
QString sanitize(const QString &text);

/// The new relative path (folders + file name + extension), using the
/// pattern that fits the video, or an empty string if there isn't enough
/// information.
QString newRelativePath(const NameInfo &info, const NamePatterns &patterns);
}
