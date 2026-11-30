// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#pragma once

#include <QList>
#include <QString>

/**
 * Sidecar subtitles of a video, tagged the way Plex/Jellyfin/Kodi expect:
 * "Movie (2010).en.srt", "Movie (2010).en.forced.srt", "Movie (2010).de.sdh.srt".
 * Read-only.
 */
namespace Subtitles
{
struct Found {
    QString path;
    QString tag; // e.g. ".en.forced", or "" when the file has no language
    QString extension; // e.g. "srt", without the dot
};

/// True for .srt, .ass, .ssa, .vtt, .sub, .idx and .sup files.
bool isSubtitleFile(const QString &fileName);

/// "English" -> ".en", ".eng.forced" -> ".en.forced", "2_English_SDH" -> ".en.sdh".
/// Unknown words are kept.
QString tagFromName(const QString &name);

/**
 * Looks for:
 * - "Movie.en.srt" next to the video
 * - Subs/ or Subtitles/: by name prefix, or Subs/<video name>/ (TV releases)
 * - anything in Subs/ if the video is alone in its folder (movie releases)
 */
QList<Found> findFor(const QString &videoPath);
}
