// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#include "subtitles.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QMimeDatabase>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>

using namespace Qt::Literals::StringLiterals;

namespace
{
const QStringList subtitleExtensions{u"srt"_s, u"ass"_s, u"ssa"_s, u"vtt"_s, u"sub"_s, u"idx"_s, u"sup"_s};
const QStringList subsFolderNames{u"Subs"_s, u"subs"_s, u"Subtitles"_s, u"subtitles"_s, u"Sub"_s, u"sub"_s};

// Language names and codes as they appear in releases -> two-letter codes.
const QHash<QString, QString> &languages()
{
    static const QHash<QString, QString> table{
        {u"english"_s, u"en"_s},    {u"eng"_s, u"en"_s},        {u"en"_s, u"en"_s},
        {u"french"_s, u"fr"_s},     {u"fre"_s, u"fr"_s},        {u"fra"_s, u"fr"_s},     {u"fr"_s, u"fr"_s},
        {u"german"_s, u"de"_s},     {u"ger"_s, u"de"_s},        {u"deu"_s, u"de"_s},     {u"de"_s, u"de"_s},
        {u"spanish"_s, u"es"_s},    {u"spa"_s, u"es"_s},        {u"es"_s, u"es"_s},
        {u"italian"_s, u"it"_s},    {u"ita"_s, u"it"_s},        {u"it"_s, u"it"_s},
        {u"portuguese"_s, u"pt"_s}, {u"por"_s, u"pt"_s},        {u"pt"_s, u"pt"_s},
        {u"brazilian"_s, u"pt-BR"_s}, {u"pt-br"_s, u"pt-BR"_s},
        {u"japanese"_s, u"ja"_s},   {u"jpn"_s, u"ja"_s},        {u"ja"_s, u"ja"_s},
        {u"chinese"_s, u"zh"_s},    {u"chi"_s, u"zh"_s},        {u"zho"_s, u"zh"_s},     {u"zh"_s, u"zh"_s},
        {u"korean"_s, u"ko"_s},     {u"kor"_s, u"ko"_s},        {u"ko"_s, u"ko"_s},
        {u"russian"_s, u"ru"_s},    {u"rus"_s, u"ru"_s},        {u"ru"_s, u"ru"_s},
        {u"dutch"_s, u"nl"_s},      {u"dut"_s, u"nl"_s},        {u"nld"_s, u"nl"_s},     {u"nl"_s, u"nl"_s},
        {u"polish"_s, u"pl"_s},     {u"pol"_s, u"pl"_s},        {u"pl"_s, u"pl"_s},
        {u"swedish"_s, u"sv"_s},    {u"swe"_s, u"sv"_s},        {u"sv"_s, u"sv"_s},
        {u"norwegian"_s, u"no"_s},  {u"nor"_s, u"no"_s},        {u"no"_s, u"no"_s},
        {u"danish"_s, u"da"_s},     {u"dan"_s, u"da"_s},        {u"da"_s, u"da"_s},
        {u"finnish"_s, u"fi"_s},    {u"fin"_s, u"fi"_s},        {u"fi"_s, u"fi"_s},
        {u"arabic"_s, u"ar"_s},     {u"ara"_s, u"ar"_s},        {u"ar"_s, u"ar"_s},
        {u"hebrew"_s, u"he"_s},     {u"heb"_s, u"he"_s},        {u"he"_s, u"he"_s},
        {u"turkish"_s, u"tr"_s},    {u"tur"_s, u"tr"_s},        {u"tr"_s, u"tr"_s},
        {u"czech"_s, u"cs"_s},      {u"cze"_s, u"cs"_s},        {u"ces"_s, u"cs"_s},     {u"cs"_s, u"cs"_s},
        {u"hungarian"_s, u"hu"_s},  {u"hun"_s, u"hu"_s},        {u"hu"_s, u"hu"_s},
        {u"greek"_s, u"el"_s},      {u"gre"_s, u"el"_s},        {u"ell"_s, u"el"_s},     {u"el"_s, u"el"_s},
        {u"thai"_s, u"th"_s},       {u"tha"_s, u"th"_s},        {u"th"_s, u"th"_s},
        {u"vietnamese"_s, u"vi"_s}, {u"vie"_s, u"vi"_s},        {u"vi"_s, u"vi"_s},
        {u"indonesian"_s, u"id"_s}, {u"ind"_s, u"id"_s},        {u"id"_s, u"id"_s},
        {u"hindi"_s, u"hi"_s},      {u"hin"_s, u"hi"_s},
        {u"romanian"_s, u"ro"_s},   {u"rum"_s, u"ro"_s},        {u"ron"_s, u"ro"_s},     {u"ro"_s, u"ro"_s},
        {u"ukrainian"_s, u"uk"_s},  {u"ukr"_s, u"uk"_s},        {u"uk"_s, u"uk"_s},
    };
    return table;
}

QStringList videosIn(const QString &folder)
{
    static const QMimeDatabase mimeDb;
    QStringList videos;
    const QFileInfoList files = QDir(folder).entryInfoList(QDir::Files);
    for (const QFileInfo &file : files) {
        if (mimeDb.mimeTypeForFile(file, QMimeDatabase::MatchExtension).name().startsWith("video/"_L1)) {
            videos.append(file.fileName());
        }
    }
    return videos;
}

QFileInfoList subtitlesIn(const QString &folder)
{
    QFileInfoList result;
    const QFileInfoList files = QDir(folder).entryInfoList(QDir::Files, QDir::Name);
    for (const QFileInfo &file : files) {
        if (Subtitles::isSubtitleFile(file.fileName())) {
            result.append(file);
        }
    }
    return result;
}

// "<base>.en.srt" -> ".en", "<base>.srt" -> "", anything else -> null
QString remainderAfter(const QString &base, const QFileInfo &file)
{
    const QString name = file.fileName();
    const QString suffix = u'.' + file.suffix();
    if (!name.startsWith(base) || name.size() < base.size() + suffix.size()) {
        return QString();
    }
    QString remainder = name.mid(base.size(), name.size() - base.size() - suffix.size());
    if (!remainder.isEmpty() && !remainder.startsWith(u'.')) {
        return QString(); // "Movie2.srt" doesn't belong to "Movie"
    }
    return remainder.isNull() ? u""_s : remainder;
}
}

bool Subtitles::isSubtitleFile(const QString &fileName)
{
    return subtitleExtensions.contains(QFileInfo(fileName).suffix().toLower());
}

QString Subtitles::tagFromName(const QString &name)
{
    static const QRegularExpression separators(u"[._ \\-\\[\\]()]+"_s);
    QStringList words = name.toLower().split(separators, Qt::SkipEmptyParts);

    QString language;
    QStringList flags;
    QStringList unknown;
    for (const QString &word : std::as_const(words)) {
        if (word.size() <= 2 && word.front().isDigit()) {
            continue; // track numbers like "2_English"
        }
        if (word == "forced"_L1 || word == "foreign"_L1) {
            flags.append(u"forced"_s);
        } else if (word == "sdh"_L1 || word == "cc"_L1 || (word == "hi"_L1 && !language.isEmpty())) {
            flags.append(u"sdh"_s); // for the deaf and hard of hearing
        } else if (word == "default"_L1) {
            flags.append(u"default"_s);
        } else if (languages().contains(word)) {
            if (language.isEmpty()) {
                language = languages().value(word); // a second language word ("Brazilian Portuguese") adds nothing
            }
        } else {
            unknown.append(word);
        }
    }

    // Keep unknown words so different subtitles stay different.
    QStringList parts;
    if (!language.isEmpty()) {
        parts.append(language);
    }
    parts.append(unknown);
    flags.removeDuplicates();
    parts.append(flags);
    return parts.isEmpty() ? QString(u""_s) : u'.' + parts.join(u'.');
}

QList<Subtitles::Found> Subtitles::findFor(const QString &videoPath)
{
    const QFileInfo video(videoPath);
    const QString folder = video.absolutePath();
    const QString base = video.completeBaseName();

    // "Movie.Extended.en.srt" belongs to "Movie.Extended.mkv", not "Movie.mkv".
    QStringList longerBases;
    const QStringList videos = videosIn(folder);
    for (const QString &other : videos) {
        const QString otherBase = QFileInfo(other).completeBaseName();
        if (otherBase.size() > base.size() && otherBase.startsWith(base)) {
            longerBases.append(otherBase);
        }
    }
    auto belongsToLongerName = [&longerBases](const QFileInfo &file) {
        return std::ranges::any_of(longerBases, [&file](const QString &longer) {
            return !remainderAfter(longer, file).isNull();
        });
    };

    QList<Found> found;
    QSet<QString> seen; // the same file must never be listed twice
    auto add = [&found, &seen](const QFileInfo &file, const QString &tag) {
        const QString canonical = file.canonicalFilePath();
        if (!canonical.isEmpty() && !seen.contains(canonical)) {
            seen.insert(canonical);
            found.append({file.absoluteFilePath(), tag, file.suffix().toLower()});
        }
    };

    for (const QFileInfo &file : subtitlesIn(folder)) {
        const QString remainder = remainderAfter(base, file);
        if (!remainder.isNull() && !belongsToLongerName(file)) {
            add(file, tagFromName(remainder));
        }
    }

    const bool onlyVideo = videos.size() == 1;
    for (const QString &subsName : subsFolderNames) {
        const QString subsFolder = folder + u'/' + subsName;
        if (!QFileInfo(subsFolder).isDir()) {
            continue;
        }
        // "Subs/<video name>/2_English.srt" (TV releases)
        for (const QFileInfo &file : subtitlesIn(subsFolder + u'/' + base)) {
            add(file, tagFromName(file.completeBaseName()));
        }
        // "Subs/Movie.en.srt", or "Subs/English.srt" if this is the only video
        for (const QFileInfo &file : subtitlesIn(subsFolder)) {
            const QString remainder = remainderAfter(base, file);
            if (!remainder.isNull() && !belongsToLongerName(file)) {
                add(file, tagFromName(remainder));
            } else if (onlyVideo) {
                add(file, tagFromName(file.completeBaseName()));
            }
        }
    }

    // Releases often ship e.g. 2_English.srt and 3_English.srt (one is
    // usually SDH, unlabelled). Number duplicates: .en, .en.2, .en.3
    QHash<QString, int> used;
    for (Found &sub : found) {
        const QString key = sub.tag.toLower() + u'|' + sub.extension;
        const int count = ++used[key];
        if (count > 1) {
            sub.tag += u'.' + QString::number(count);
        }
    }
    return found;
}
