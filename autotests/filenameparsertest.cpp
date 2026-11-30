// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#include <QTest>

#include "filenameparser.h"

using namespace Qt::Literals::StringLiterals;

class FilenameParserTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void parse_data();
    void parse();
};

void FilenameParserTest::parse_data()
{
    QTest::addColumn<QString>("fileName");
    QTest::addColumn<QString>("title");
    QTest::addColumn<int>("year");
    QTest::addColumn<int>("season");
    QTest::addColumn<int>("episode");
    QTest::addColumn<int>("lastEpisode");
    QTest::addColumn<int>("absoluteEpisode");
    QTest::addColumn<QString>("group");
    QTest::addColumn<QString>("resolution");

    // clang-format off
    QTest::newRow("scene episode")
        << u"Show.Name.S01E02.Episode.Title.720p.HDTV.x264-GRP.mkv"_s
        << u"Show Name"_s << -1 << 1 << 2 << -1 << -1 << u"GRP"_s << u"720p"_s;
    QTest::newRow("double episode")
        << u"Show.Name.S03E09E10.1080p.WEB-DL.mkv"_s
        << u"Show Name"_s << -1 << 3 << 9 << 10 << -1 << QString() << u"1080p"_s;
    QTest::newRow("show with year")
        << u"Doctor.Who.2005.S01E01.Rose.mkv"_s
        << u"Doctor Who"_s << 2005 << 1 << 1 << -1 << -1 << QString() << QString();
    QTest::newRow("1x02 style")
        << u"Show Name 1x02 Pilot.avi"_s
        << u"Show Name"_s << -1 << 1 << 2 << -1 << -1 << QString() << QString();
    QTest::newRow("scene movie")
        << u"Some.Movie.2010.1080p.BluRay.x264-SPARKS.mkv"_s
        << u"Some Movie"_s << 2010 << -1 << -1 << -1 << -1 << u"SPARKS"_s << u"1080p"_s;
    QTest::newRow("plex style movie")
        << u"Some Movie (2010).mp4"_s
        << u"Some Movie"_s << 2010 << -1 << -1 << -1 << -1 << QString() << QString();
    QTest::newRow("title starts with a year")
        << u"2001 A Space Odyssey (1968) 2160p.mkv"_s
        << u"2001 A Space Odyssey"_s << 1968 << -1 << -1 << -1 << -1 << QString() << u"2160p"_s;
    QTest::newRow("title contains future year")
        << u"Blade.Runner.2049.2017.4K.mkv"_s
        << u"Blade Runner 2049"_s << 2017 << -1 << -1 << -1 << -1 << QString() << u"2160p"_s;
    QTest::newRow("hyphen in title")
        << u"Spider-Man.mkv"_s
        << u"Spider-Man"_s << -1 << -1 << -1 << -1 << -1 << QString() << QString();
    QTest::newRow("fansub anime")
        << u"[SubsPlease] Frieren - 12 (1080p) [ABCD1234].mkv"_s
        << u"Frieren"_s << -1 << -1 << -1 << -1 << 12 << u"SubsPlease"_s << u"1080p"_s;
    QTest::newRow("fansub anime v2, 3 digits")
        << u"[Group] One Piece - 1071v2 [720p].mkv"_s
        << u"One Piece"_s << -1 << -1 << -1 << -1 << 1071 << u"Group"_s << u"720p"_s;
    QTest::newRow("underscores and WxH")
        << u"[Fansub]_Some_Anime_-_05_[1920x1080].mkv"_s
        << u"Some Anime"_s << -1 << -1 << -1 << -1 << 5 << u"Fansub"_s << u"1080p"_s;
    QTest::newRow("fansub S2")
        << u"[SubsPlease] Oshi no Ko S2 - 05 (1080p) [A1B2C3D4].mkv"_s
        << u"Oshi no Ko"_s << -1 << 2 << 5 << -1 << -1 << u"SubsPlease"_s << u"1080p"_s;
    QTest::newRow("fansub 2nd Season")
        << u"[Group] Spy x Family 2nd Season - 03 [720p].mkv"_s
        << u"Spy x Family"_s << -1 << 2 << 3 << -1 << -1 << u"Group"_s << u"720p"_s;
    QTest::newRow("fansub Season 3")
        << u"[Group] Mushoku Tensei Season 3 - 10.mkv"_s
        << u"Mushoku Tensei"_s << -1 << 3 << 10 << -1 << -1 << u"Group"_s << QString();
    QTest::newRow("title ending in a number isn't a season")
        << u"[Group] Kaiju No. 8 - 04 (1080p).mkv"_s
        << u"Kaiju No. 8"_s << -1 << -1 << -1 << -1 << 4 << u"Group"_s << u"1080p"_s;
    QTest::newRow("bonus note and year in tag brackets")
        << u"Ninja Scroll, with Commentary (1993 BluRay - 1080p TRI Audio).mkv"_s
        << u"Ninja Scroll"_s << 1993 << -1 << -1 << -1 << -1 << QString() << u"1080p"_s;
    QTest::newRow("Ep. 01 with episode title")
        << u"Ninja Scroll (The Series) - Ep. 01 - Tragedy in the Hidden Village (1080p BluRay - DUAL Audio).mkv"_s
        << u"Ninja Scroll The Series"_s << -1 << -1 << -1 << -1 << 1 << QString() << u"1080p"_s;
    QTest::newRow("Episode 12")
        << u"Cowboy Bebop Episode 12.mkv"_s
        << u"Cowboy Bebop"_s << -1 << -1 << -1 << -1 << 12 << QString() << QString();
    QTest::newRow("director's cut")
        << u"Blade Runner (1982) Director's Cut 1080p.mkv"_s
        << u"Blade Runner"_s << 1982 << -1 << -1 << -1 << -1 << QString() << u"1080p"_s;
    QTest::newRow("edition before year")
        << u"Aliens.Special.Edition.1986.720p.mkv"_s
        << u"Aliens"_s << 1986 << -1 << -1 << -1 << -1 << QString() << u"720p"_s;
    QTest::newRow("title with a word like Episode")
        << u"Star Wars Episode IV A New Hope (1977).mkv"_s
        << u"Star Wars Episode IV A New Hope"_s << 1977 << -1 << -1 << -1 << -1 << QString() << QString();
    // clang-format on
}

void FilenameParserTest::parse()
{
    QFETCH(QString, fileName);

    const ParsedName parsed = FilenameParser::parse(fileName);

    QTEST(parsed.title, "title");
    QTEST(parsed.year, "year");
    QTEST(parsed.season, "season");
    QTEST(parsed.episode, "episode");
    QTEST(parsed.lastEpisode, "lastEpisode");
    QTEST(parsed.absoluteEpisode, "absoluteEpisode");
    QTEST(parsed.releaseGroup, "group");
    QTEST(parsed.resolution, "resolution");
}

QTEST_GUILESS_MAIN(FilenameParserTest)

#include "filenameparsertest.moc"
