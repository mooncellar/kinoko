// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#pragma once

#include <QString>

/// Guesses from a file name. Unknown numbers are -1.
struct ParsedName {
    QString title;
    int year = -1;
    int season = -1;
    int episode = -1;
    int lastEpisode = -1; // for double episodes like S01E01E02
    int absoluteEpisode = -1; // anime style: "[Group] Show - 12"
    QString releaseGroup;
    QString resolution; // normalized, e.g. "1080p"
    bool fansubStyle = false; // starts with "[Group]", typical for anime

    /// Anime release naming: "[Group] Show - 12" or "[Group] Show S2 - 05".
    bool looksLikeAnime() const
    {
        return fansubStyle || absoluteEpisode >= 0;
    }

    bool isEpisode() const
    {
        return episode >= 0 || absoluteEpisode >= 0;
    }
};

namespace FilenameParser
{
/**
 * Handles scene names ("Show.Name.S01E02.1080p.WEB-DL-GROUP.mkv"), fansub
 * names ("[Group] Show - 12 (1080p).mkv") and plain ones ("Movie (2010).mkv").
 * See autotests/filenameparsertest.cpp for the cases covered.
 */
ParsedName parse(const QString &fileName);
}
