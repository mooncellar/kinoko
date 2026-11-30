// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <QTest>

#include <KLocalizedString>

#include "fileops.h"

using namespace Qt::Literals::StringLiterals;

class FileOpsTest : public QObject
{
    Q_OBJECT

private:
    static void writeFile(const QString &path, const QByteArray &content)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(content);
    }
    static QByteArray readFile(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

private Q_SLOTS:
    void initTestCase()
    {
        KLocalizedString::setApplicationDomain("kinoko");
    }

    // In the build folder on Btrfs this takes the instant "reflink" path.
    void copyVerifiedOnBuildDrive()
    {
        QTemporaryDir dir(QCoreApplication::applicationDirPath() + u"/copy-XXXXXX"_s);
        const QString from = dir.filePath(u"a.mkv"_s);
        const QString to = dir.filePath(u"b.mkv"_s);
        const QByteArray content(5 * 1024 * 1024, 'r');
        writeFile(from, content);
        QCOMPARE(FileOps::copyVerified(from, to), QString());
        QCOMPARE(readFile(to), content);
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files | QDir::Hidden).size(), 2);
    }

    void movesFile()
    {
        QTemporaryDir dir;
        const QString from = dir.filePath(u"old.mkv"_s);
        const QString to = dir.filePath(u"new.mkv"_s);
        writeFile(from, "video");

        QCOMPARE(FileOps::moveFile(from, to), QString());
        QVERIFY(!QFile::exists(from));
        QCOMPARE(readFile(to), "video");
    }

    void neverOverwrites()
    {
        QTemporaryDir dir;
        const QString from = dir.filePath(u"a.mkv"_s);
        const QString to = dir.filePath(u"b.mkv"_s);
        writeFile(from, "aaa");
        writeFile(to, "bbb");

        QVERIFY(!FileOps::moveFile(from, to).isEmpty()); // an error message
        QCOMPARE(readFile(from), "aaa"); // both files untouched
        QCOMPARE(readFile(to), "bbb");
    }

    void missingSource()
    {
        QTemporaryDir dir;
        QVERIFY(!FileOps::moveFile(dir.filePath(u"nope.mkv"_s), dir.filePath(u"x.mkv"_s)).isEmpty());
        QVERIFY(!QFile::exists(dir.filePath(u"x.mkv"_s)));
    }

    void missingTargetFolder()
    {
        // moveFile doesn't create folders; the Renamer does that first.
        QTemporaryDir dir;
        const QString from = dir.filePath(u"a.mkv"_s);
        writeFile(from, "aaa");
        QVERIFY(!FileOps::moveFile(from, dir.filePath(u"sub/a.mkv"_s)).isEmpty());
        QCOMPARE(readFile(from), "aaa");
    }

    void copyVerifiedMakesIdenticalCopy()
    {
        QTemporaryDir dir;
        const QString from = dir.filePath(u"a.mkv"_s);
        const QString to = dir.filePath(u"b.mkv"_s);
        QByteArray content(20 * 1024 * 1024 + 123, 'x'); // more than two chunks
        content[5] = 'y';
        writeFile(from, content);
        const QDateTime old = QDateTime::currentDateTime().addYears(-3);
        {
            QFile f(from);
            QVERIFY(f.open(QIODevice::ReadWrite));
            QVERIFY(f.setFileTime(old, QFileDevice::FileModificationTime));
        }

        qint64 lastProgress = 0;
        QCOMPARE(FileOps::copyVerified(from, to, nullptr, [&](qint64 done) {
                     lastProgress = done;
                 }),
                 QString());
        QCOMPARE(readFile(to), content);
        QCOMPARE(readFile(from), content); // original still there
        QCOMPARE(lastProgress, content.size());
        QCOMPARE(QFileInfo(to).lastModified().toSecsSinceEpoch(), old.toSecsSinceEpoch());
        // No temporary files left behind.
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files | QDir::Hidden).size(), 2);
    }

    void copyVerifiedNeverOverwrites()
    {
        QTemporaryDir dir;
        writeFile(dir.filePath(u"a.mkv"_s), "aaa");
        writeFile(dir.filePath(u"b.mkv"_s), "bbb");
        QVERIFY(!FileOps::copyVerified(dir.filePath(u"a.mkv"_s), dir.filePath(u"b.mkv"_s)).isEmpty());
        QCOMPARE(readFile(dir.filePath(u"b.mkv"_s)), "bbb");
    }

    // /tmp and the build folder are usually on different drives (tmpfs and
    // the disk), which is exactly the case this is for.
    void moveAcrossDrives()
    {
        QTemporaryDir source; // in /tmp
        QTemporaryDir target(QCoreApplication::applicationDirPath() + u"/xdev-XXXXXX"_s);
        QVERIFY(source.isValid() && target.isValid());
        if (QStorageInfo(source.path()).device() == QStorageInfo(target.path()).device()) {
            qWarning("Both folders are on the same drive: this only tests a plain rename.");
        }

        const QString from = source.filePath(u"movie.mkv"_s);
        const QString to = target.filePath(u"Movie (2010).mkv"_s);
        const QByteArray content(3 * 1024 * 1024, 'm');
        writeFile(from, content);

        QCOMPARE(FileOps::moveFileAnywhere(from, to), QString());
        QVERIFY(!QFile::exists(from));
        QCOMPARE(readFile(to), content);

        // And back again, like undo does.
        QCOMPARE(FileOps::moveFileAnywhere(to, from), QString());
        QVERIFY(!QFile::exists(to));
        QCOMPARE(readFile(from), content);
    }

    void cancelLeavesOriginal()
    {
        QTemporaryDir source;
        QTemporaryDir target(QCoreApplication::applicationDirPath() + u"/xdev-XXXXXX"_s);
        const QString from = source.filePath(u"movie.mkv"_s);
        const QString to = target.filePath(u"movie.mkv"_s);
        writeFile(from, QByteArray(20 * 1024 * 1024, 'c'));

        const std::atomic_bool cancel = true;
        QVERIFY(!FileOps::copyVerified(from, to, &cancel).isEmpty());
        QVERIFY(QFile::exists(from));
        QVERIFY(!QFile::exists(to));
        QCOMPARE(QDir(target.path()).entryList(QDir::Files | QDir::Hidden).size(), 0); // no leftovers
    }
};

QTEST_GUILESS_MAIN(FileOpsTest)

#include "fileopstest.moc"
