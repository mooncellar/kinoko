// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#include <QTest>

#include "nameformatter.h"

using namespace Qt::Literals::StringLiterals;

namespace
{
const NamePatterns simple{
    .movie = u"{n} ({y})"_s,
    .episode = u"{n} - S{s00}E{e00} - {t}"_s,
    .absolute = u"{n} - {a00} - {t}"_s,
};
const NamePatterns withFolders{
    .movie = u"{n} ({y})/{n} ({y})"_s,
    .episode = u"{n} ({y})/Season {s00}/{n} ({y}) - S{s00}E{e00} - {t}"_s,
    .absolute = u"{n}/{n} - {a00}"_s,
};
}

class NameFormatterTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void newFileName_data();
    void newFileName();
    void folders_data();
    void folders();
    void sanitize();
};

void NameFormatterTest::newFileName_data()
{
    QTest::addColumn<NameInfo>("info");
    QTest::addColumn<QString>("expected");

    // clang-format off
    QTest::newRow("movie")
        << NameInfo{.title = u"Some Movie"_s, .year = 2010, .extension = u"mkv"_s}
        << u"Some Movie (2010).mkv"_s;
    QTest::newRow("movie without year")
        << NameInfo{.title = u"Some Movie"_s, .extension = u"mp4"_s}
        << u"Some Movie.mp4"_s;
    QTest::newRow("colon in title")
        << NameInfo{.title = u"2001: A Space Odyssey"_s, .year = 1968, .extension = u"mkv"_s}
        << u"2001 - A Space Odyssey (1968).mkv"_s;
    QTest::newRow("episode")
        << NameInfo{.title = u"Game of Thrones"_s, .year = 2011, .season = 1, .episode = 2, .episodeTitle = u"The Kingsroad"_s, .extension = u"mkv"_s}
        << u"Game of Thrones - S01E02 - The Kingsroad.mkv"_s;
    QTest::newRow("episode without title")
        << NameInfo{.title = u"Show"_s, .season = 1, .episode = 2, .extension = u"mkv"_s}
        << u"Show - S01E02.mkv"_s;
    QTest::newRow("double episode")
        << NameInfo{.title = u"Show"_s, .season = 3, .episode = 9, .lastEpisode = 10, .episodeTitle = u"Part One"_s, .extension = u"mkv"_s}
        << u"Show - S03E09-E10 - Part One.mkv"_s;
    QTest::newRow("anime absolute")
        << NameInfo{.title = u"Frieren: Beyond Journey's End"_s, .absoluteEpisode = 5, .extension = u"mkv"_s}
        << u"Frieren - Beyond Journey's End - 05.mkv"_s;
    QTest::newRow("slash and question mark")
        << NameInfo{.title = u"Who/What?"_s, .year = 2020, .extension = u"mkv"_s}
        << u"Who-What (2020).mkv"_s;
    QTest::newRow("no title")
        << NameInfo{.season = 1, .episode = 1, .extension = u"mkv"_s}
        << QString();
    // clang-format on
}

void NameFormatterTest::newFileName()
{
    QFETCH(NameInfo, info);
    QTEST(NameFormatter::newRelativePath(info, simple), "expected");
}

void NameFormatterTest::folders_data()
{
    QTest::addColumn<NameInfo>("info");
    QTest::addColumn<QString>("pattern");
    QTest::addColumn<QString>("expected");

    const NameInfo episode{.title = u"Game of Thrones"_s, .year = 2011, .season = 1, .episode = 2, .episodeTitle = u"The Kingsroad"_s, .extension = u"mkv"_s};

    // clang-format off
    QTest::newRow("plex movie")
        << NameInfo{.title = u"Some Movie"_s, .year = 2010, .extension = u"mkv"_s} << withFolders.movie
        << u"Some Movie (2010)/Some Movie (2010).mkv"_s;
    QTest::newRow("plex episode")
        << episode << withFolders.episode
        << u"Game of Thrones (2011)/Season 01/Game of Thrones (2011) - S01E02 - The Kingsroad.mkv"_s;
    QTest::newRow("missing year leaves no empty brackets in folders")
        << NameInfo{.title = u"Show"_s, .season = 2, .episode = 3, .extension = u"mkv"_s} << withFolders.episode
        << u"Show/Season 02/Show - S02E03.mkv"_s;
    QTest::newRow("slash in a title never makes a folder")
        << NameInfo{.title = u"Face/Off"_s, .year = 1997, .extension = u"mkv"_s} << withFolders.movie
        << u"Face-Off (1997)/Face-Off (1997).mkv"_s;
    QTest::newRow("can't climb out with ..")
        << episode << u"../../{n}/./{n}"_s
        << u"Game of Thrones/Game of Thrones.mkv"_s;
    QTest::newRow("leading and double slashes")
        << episode << u"/{n}//{t}"_s
        << u"Game of Thrones/The Kingsroad.mkv"_s;
    QTest::newRow("title of only dots")
        << NameInfo{.title = u".."_s, .extension = u"mkv"_s} << u"{n}/{n}"_s
        << QString();
    // clang-format on
}

void NameFormatterTest::folders()
{
    QFETCH(NameInfo, info);
    QFETCH(QString, pattern);
    QTEST(NameFormatter::newRelativePath(info, NamePatterns{pattern, pattern, pattern}), "expected");
}

void NameFormatterTest::sanitize()
{
    QCOMPARE(NameFormatter::sanitize(u"  Mr. Robot...  "_s), u"Mr. Robot"_s);
    QCOMPARE(NameFormatter::sanitize(u"A <B> \"C\" *D* |E|"_s), u"A B C D -E-"_s);
}

QTEST_GUILESS_MAIN(NameFormatterTest)

#include "nameformattertest.moc"
