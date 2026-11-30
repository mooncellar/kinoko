// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#include "filenameparser.h"

#include <QDate>
#include <QRegularExpression>

#include <algorithm>

using namespace Qt::Literals::StringLiterals;

namespace
{
constexpr auto ci = QRegularExpression::CaseInsensitiveOption;

const QRegularExpression leadingGroupRe(u"^\\s*\\[([^\\]]+)\\]\\s*"_s);
// "[ABCD1234]" CRC tags
const QRegularExpression crcRe(u"[\\[(][0-9A-F]{8}[\\])]"_s, ci);
const QRegularExpression extensionRe(u"\\.(mkv|mp4|m4v|avi|mov|wmv|webm|ts|m2ts|mpe?g|flv|ogv)$"_s, ci);

const QRegularExpression resolutionRe(u"\\b(2160|1440|1080|720|576|480)[pi]\\b|\\b(4K|UHD)\\b|\\b\\d{3,4}x(\\d{3,4})\\b"_s, ci);
// S01E02, S01E02E03, S01E02-E03, s1e2
const QRegularExpression seasonEpisodeRe(u"\\bS(\\d{1,2})[ ._-]?E(\\d{1,3})(?:[ ._-]?E(\\d{1,3}))?\\b"_s, ci);
// 1x02
const QRegularExpression crossEpisodeRe(u"\\b(\\d{1,2})x(\\d{2,3})\\b"_s);
// "Show - 12", "Show - 012v2"
// "Ep. 01", "Episode 12"
const QRegularExpression episodeWordRe(u"\\b(?:Ep\\.?|Episode)\\s*(\\d{1,4})\\b"_s, ci);
// Edition/bonus notes that end the title (", with Commentary", "Director's Cut", ...)
const QRegularExpression editionRe(
    u"[,\\s-]*\\b(?:with\\s+commentary|director'?s\\s+cut|extended\\s+(?:cut|edition)|special\\s+edition|theatrical\\s+(?:cut|version)|"
    "final\\s+cut|uncut|remastered|criterion(?:\\s+collection)?|\\d+(?:st|nd|rd|th)\\s+anniversary(?:\\s+edition)?|imax\\s+edition)\\b"_s,
    ci);
// "Show S2 - 05", "Show Season 2 - 05", "Show 2nd Season - 05"
const QRegularExpression animeSeasonRe(u"\\b(?:S(\\d{1,2})|Season\\s*(\\d{1,2})|(\\d{1,2})(?:st|nd|rd|th)\\s+Season)$"_s, ci);
const QRegularExpression absoluteEpisodeRe(u"\\s-\\s(\\d{1,4})(?:v\\d)?(?=\\s|\\[|\\(|$)"_s);
const QRegularExpression yearRe(u"(?<![\\d])(19\\d{2}|20\\d{2})(?![\\dpix])"_s, ci);
// Anything from here on is release info, not title.
const QRegularExpression qualityTagRe(u"\\b(blu-?ray|bdrip|brrip|web-?dl|webrip|web|hdtv|dvdrip|remux|x26[45]|h[ .]?26[45]|hevc|avc|10bit|hdr|aac|dts|ac3|proper|repack|extended|unrated|multi)\\b"_s,
                                      ci);
const QRegularExpression trailingGroupRe(u"-([A-Za-z0-9]+)$"_s);

int toInt(const QString &text)
{
    return text.isEmpty() ? -1 : text.toInt();
}
}

ParsedName FilenameParser::parse(const QString &fileName)
{
    ParsedName result;

    QString name = fileName;
    name.remove(extensionRe);
    name.remove(crcRe);

    if (const auto m = leadingGroupRe.match(name); m.hasMatch()) {
        result.releaseGroup = m.captured(1).trimmed();
        result.fansubStyle = true;
        name.remove(0, m.capturedLength());
    }

    if (!name.contains(u' ')) {
        name.replace(u'.', u' ').replace(u'_', u' ');
    }
    name = name.simplified();

    // Every marker we recognise also ends the title.
    qsizetype titleEnd = name.size();
    auto markEnd = [&titleEnd](qsizetype pos) {
        titleEnd = std::min(titleEnd, pos);
    };

    if (const auto m = resolutionRe.match(name); m.hasMatch()) {
        if (!m.captured(1).isEmpty()) {
            result.resolution = m.captured(1) + u'p';
        } else if (!m.captured(2).isEmpty()) {
            result.resolution = u"2160p"_s;
        } else {
            result.resolution = m.captured(3) + u'p';
        }
        markEnd(m.capturedStart());
    }

    if (const auto m = seasonEpisodeRe.match(name); m.hasMatch()) {
        result.season = toInt(m.captured(1));
        result.episode = toInt(m.captured(2));
        result.lastEpisode = toInt(m.captured(3));
        markEnd(m.capturedStart());
    } else if (const auto m = crossEpisodeRe.match(name); m.hasMatch()) {
        result.season = toInt(m.captured(1));
        result.episode = toInt(m.captured(2));
        markEnd(m.capturedStart());
    } else if (const auto m = episodeWordRe.match(name); m.hasMatch() && m.capturedStart() > 0) {
        // No season: treat as absolute, the matcher converts it.
        result.absoluteEpisode = toInt(m.captured(1));
        markEnd(m.capturedStart());
    } else if (const auto m = absoluteEpisodeRe.match(name); m.hasMatch()) {
        markEnd(m.capturedStart());
        const QString beforeEpisode = name.left(m.capturedStart()).trimmed();
        if (const auto s = animeSeasonRe.match(beforeEpisode); s.hasMatch()) {
            result.season = toInt(s.captured(1) + s.captured(2) + s.captured(3)); // only one of them is set
            result.episode = toInt(m.captured(1));
            markEnd(s.capturedStart());
        } else {
            result.absoluteEpisode = toInt(m.captured(1));
        }
    }

    // Skip a year at the very start ("2001 A Space Odyssey (1968)") and
    // future years ("Blade Runner 2049 (2017)").
    const int maxYear = QDate::currentDate().year() + 1;
    auto it = yearRe.globalMatch(name);
    while (it.hasNext()) {
        const auto m = it.next();
        const int year = m.captured(1).toInt();
        if (m.capturedStart() > 0 && year <= maxYear) {
            result.year = year;
            if (m.capturedStart() < titleEnd) {
                markEnd(m.capturedStart());
                break;
            }
        }
    }

    if (const auto m = editionRe.match(name); m.hasMatch() && m.capturedStart() > 0) {
        markEnd(m.capturedStart());
    }

    if (const auto m = qualityTagRe.match(name); m.hasMatch() && m.capturedStart() > 0) {
        markEnd(m.capturedStart());
    }

    // Trailing "-GROUP" only after release info (else "Spider-Man" -> "Man"),
    // and not when the last word is a tag itself ("WEB-DL").
    const QString lastWord = name.section(u' ', -1);
    const auto lastWordTag = qualityTagRe.match(lastWord);
    const bool lastWordIsTag = lastWordTag.hasMatch() && lastWordTag.capturedLength() == lastWord.size();
    if (result.releaseGroup.isEmpty() && titleEnd < name.size() && !lastWordIsTag) {
        if (const auto m = trailingGroupRe.match(name); m.hasMatch() && m.capturedStart() > titleEnd) {
            result.releaseGroup = m.captured(1);
        }
    }

    QString title = name.left(titleEnd);
    while (!title.isEmpty() && u" -_([{,"_s.contains(title.back())) {
        title.chop(1);
    }
    // Brackets only confuse the TMDB search.
    title.replace(u'(', u' ').replace(u')', u' ');
    result.title = title.simplified();

    return result;
}
