// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>

#include "subtitles.h"

using namespace Qt::Literals::StringLiterals;

class SubtitlesTest : public QObject
{
    Q_OBJECT

private:
    static void touch(const QString &path)
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
    }
    // "path relative to dir" -> tag, sorted, for easy comparing.
    static QStringList describe(const QTemporaryDir &dir, const QList<Subtitles::Found> &found)
    {
        QStringList result;
        for (const auto &sub : found) {
            result.append(QDir(dir.path()).relativeFilePath(sub.path) + u" -> "_s + sub.tag);
        }
        result.sort();
        return result;
    }

private Q_SLOTS:
    void tags_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("tag");
        QTest::newRow("empty") << QString() << QString();
        QTest::newRow("code") << u".en"_s << u".en"_s;
        QTest::newRow("three letters") << u".eng"_s << u".en"_s;
        QTest::newRow("forced") << u".en.forced"_s << u".en.forced"_s;
        QTest::newRow("release style") << u"2_English"_s << u".en"_s;
        QTest::newRow("sdh") << u"3_English_SDH"_s << u".en.sdh"_s;
        QTest::newRow("hi after language") << u".eng.hi"_s << u".en.sdh"_s;
        QTest::newRow("hindi") << u"Hindi"_s << u".hi"_s;
        QTest::newRow("brazilian") << u"Brazilian.Portuguese"_s << u".pt-BR"_s;
        QTest::newRow("unknown kept") << u".signs"_s << u".signs"_s;
        QTest::newRow("forced first") << u"Forced.English"_s << u".en.forced"_s;
    }

    void tags()
    {
        QFETCH(QString, name);
        QTEST(Subtitles::tagFromName(name), "tag");
    }

    void nextToVideo()
    {
        QTemporaryDir dir;
        touch(dir.filePath(u"Movie.2010.mkv"_s));
        touch(dir.filePath(u"Movie.2010.srt"_s));
        touch(dir.filePath(u"Movie.2010.en.forced.srt"_s));
        touch(dir.filePath(u"Movie.2010.nfo"_s)); // not a subtitle
        touch(dir.filePath(u"Other.en.srt"_s)); // another video's

        QCOMPARE(describe(dir, Subtitles::findFor(dir.filePath(u"Movie.2010.mkv"_s))),
                 (QStringList{u"Movie.2010.en.forced.srt -> .en.forced"_s, u"Movie.2010.srt -> "_s}));
    }

    void longerNameKeepsItsOwn()
    {
        QTemporaryDir dir;
        touch(dir.filePath(u"Movie.mkv"_s));
        touch(dir.filePath(u"Movie.Extended.mkv"_s));
        touch(dir.filePath(u"Movie.en.srt"_s));
        touch(dir.filePath(u"Movie.Extended.en.srt"_s));

        QCOMPARE(describe(dir, Subtitles::findFor(dir.filePath(u"Movie.mkv"_s))), QStringList{u"Movie.en.srt -> .en"_s});
        QCOMPARE(describe(dir, Subtitles::findFor(dir.filePath(u"Movie.Extended.mkv"_s))), QStringList{u"Movie.Extended.en.srt -> .en"_s});
    }

    void movieSubsFolder()
    {
        QTemporaryDir dir;
        touch(dir.filePath(u"Movie.2010.1080p.mkv"_s));
        touch(dir.filePath(u"Subs/2_English.srt"_s));
        touch(dir.filePath(u"Subs/3_French.srt"_s));

        QCOMPARE(describe(dir, Subtitles::findFor(dir.filePath(u"Movie.2010.1080p.mkv"_s))),
                 (QStringList{u"Subs/2_English.srt -> .en"_s, u"Subs/3_French.srt -> .fr"_s}));
    }

    void sameLanguageTwice()
    {
        // Very common in releases: two English tracks that don't say which is which.
        QTemporaryDir dir;
        touch(dir.filePath(u"Show.S01E01.mkv"_s));
        touch(dir.filePath(u"Show.S01E02.mkv"_s));
        touch(dir.filePath(u"Subs/Show.S01E01/2_English.srt"_s));
        touch(dir.filePath(u"Subs/Show.S01E01/3_English.srt"_s));
        touch(dir.filePath(u"Subs/Show.S01E01/4_English_SDH.srt"_s));
        touch(dir.filePath(u"Subs/Show.S01E01/5_English.idx"_s));
        touch(dir.filePath(u"Subs/Show.S01E01/5_English.sub"_s));

        QCOMPARE(describe(dir, Subtitles::findFor(dir.filePath(u"Show.S01E01.mkv"_s))),
                 (QStringList{u"Subs/Show.S01E01/2_English.srt -> .en"_s,
                              u"Subs/Show.S01E01/3_English.srt -> .en.2"_s,
                              u"Subs/Show.S01E01/4_English_SDH.srt -> .en.sdh"_s,
                              u"Subs/Show.S01E01/5_English.idx -> .en"_s,
                              u"Subs/Show.S01E01/5_English.sub -> .en"_s}));
    }

    void tvSubsFolder()
    {
        QTemporaryDir dir;
        touch(dir.filePath(u"Show.S01E01.mkv"_s));
        touch(dir.filePath(u"Show.S01E02.mkv"_s));
        touch(dir.filePath(u"Subs/Show.S01E01/2_English.srt"_s));
        touch(dir.filePath(u"Subs/Show.S01E02/2_English.srt"_s));
        touch(dir.filePath(u"Subs/random.srt"_s)); // two videos: can't tell whose

        QCOMPARE(describe(dir, Subtitles::findFor(dir.filePath(u"Show.S01E01.mkv"_s))), QStringList{u"Subs/Show.S01E01/2_English.srt -> .en"_s});
    }
};

QTEST_GUILESS_MAIN(SubtitlesTest)

#include "subtitlestest.moc"
