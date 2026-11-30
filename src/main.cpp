// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#include <QApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QUrl>

#include <KAboutData>
#include <KIconTheme>
#include <KLocalizedQmlContext>
#include <KLocalizedString>

using namespace Qt::Literals::StringLiterals;

int main(int argc, char *argv[])
{
    // Breeze icons also outside Plasma
    KIconTheme::initTheme();

    QApplication app(argc, argv);

    KLocalizedString::setApplicationDomain("kinoko");

    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        QQuickStyle::setStyle(u"org.kde.desktop"_s);
    }

    KAboutData aboutData(u"kinoko"_s,
                         i18nc("@title", "Kinoko"),
                         u"1.0.0"_s,
                         i18n("Rename and organize your movies, shows and anime"),
                         KAboutLicense::GPL_V3,
                         i18n("© 2026 mooncellar"));
    aboutData.setLicense(KAboutLicense::GPL_V3, KAboutLicense::OrLaterVersions);
    aboutData.addAuthor(u"mooncellar"_s, i18nc("@info:credit", "Author"), QString(), u"https://github.com/mooncellar"_s);
    aboutData.setTranslator(i18nc("NAME OF TRANSLATORS", "Your names"), i18nc("EMAIL OF TRANSLATORS", "Your emails"));
    aboutData.setDesktopFileName(u"io.github.mooncellar.kinoko"_s);
    aboutData.setHomepage(u"https://github.com/mooncellar/kinoko"_s);
    aboutData.setBugAddress("https://github.com/mooncellar/kinoko/issues");
    // TMDB's terms require this notice
    aboutData.addCredit(i18n("The Movie Database (TMDB)"),
                        i18n("This product uses the TMDB API but is not endorsed or certified by TMDB."),
                        QString(),
                        u"https://www.themoviedb.org"_s);
    aboutData.addCredit(i18n("AniList"), i18n("Alternative anime titles"), QString(), u"https://anilist.co"_s);
    KAboutData::setApplicationData(aboutData);
    QApplication::setWindowIcon(QIcon::fromTheme(u"io.github.mooncellar.kinoko"_s, QIcon(u":/icons/io.github.mooncellar.kinoko.svg"_s)));

    QQmlApplicationEngine engine;

    KLocalization::setupLocalizedContext(&engine);

    engine.loadFromModule("io.github.mooncellar.kinoko", "Main");

    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    return app.exec();
}
