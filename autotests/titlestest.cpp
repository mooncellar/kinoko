// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#include <QTest>

#include "titles.h"

using namespace Qt::Literals::StringLiterals;

class TitlesTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void pick_data()
    {
        QTest::addColumn<QString>("language");
        QTest::addColumn<QString>("expected");

        QTest::newRow("exact") << u"es-ES"_s << u"Frieren: Tras finalizar el viaje"_s;
        QTest::newRow("other country") << u"es-AR"_s << u"Frieren: Tras finalizar el viaje"_s;
        QTest::newRow("only a summary translated") << u"de-DE"_s << u"Frieren: Beyond Journey's End"_s;
        QTest::newRow("no translation") << u"fi-FI"_s << u"Frieren: Beyond Journey's End"_s;
        QTest::newRow("original language") << u"ja-JP"_s << u"葬送のフリーレン"_s;
        QTest::newRow("original") << u"original"_s << u"葬送のフリーレン"_s;
    }

    void pick()
    {
        QFETCH(QString, language);
        QFETCH(QString, expected);

        const TitleInfo frieren{
            .originalTitle = u"葬送のフリーレン"_s,
            .originalLanguage = u"ja"_s,
            .translations = {
                {u"es-ES"_s, u"Frieren: Tras finalizar el viaje"_s},
                {u"es-MX"_s, u"Frieren: Más allá del final del viaje"_s},
                {u"de-DE"_s, QString()},
                {u"en-US"_s, u"Frieren: Beyond Journey's End"_s},
                {u"ja-JP"_s, QString()},
            },
        };
        QCOMPARE(Titles::pick(frieren, language), expected);
    }

    void pickEnglishOriginal()
    {
        // English films have an empty en-US entry: the original title is the English one.
        const TitleInfo lotr{
            .originalTitle = u"The Lord of the Rings"_s,
            .originalLanguage = u"en"_s,
            .translations = {{u"en-US"_s, QString()}, {u"es-ES"_s, u"El señor de los anillos"_s}},
        };
        QCOMPARE(Titles::pick(lotr, u"en-GB"_s), u"The Lord of the Rings"_s);
        QCOMPARE(Titles::pick(lotr, u"fi-FI"_s), u"The Lord of the Rings"_s);
        QCOMPARE(Titles::pick(lotr, u"es-MX"_s), u"El señor de los anillos"_s);
    }

    void placeholders_data()
    {
        QTest::addColumn<QStringList>("names");
        QTest::addColumn<QList<bool>>("expected");

        QTest::newRow("real titles") << QStringList{u"The Journey's End"_s, u"It Didn't Have to Be Magic..."_s} << QList<bool>{false, false};
        QTest::newRow("english") << QStringList{u"Episode 1"_s, u"Episode 2"_s} << QList<bool>{true, true};
        QTest::newRow("basque") << QStringList{u"1. Atala"_s, u"2. Atala"_s} << QList<bool>{true, true};
        QTest::newRow("finnish") << QStringList{u"Jakso 1"_s, u"Jakso 02"_s} << QList<bool>{true, true};
        QTest::newRow("mixed") << QStringList{u"Espectros de los difuntos"_s, u"Episodio 2"_s, u"Episodio 3"_s} << QList<bool>{false, true, true};
        QTest::newRow("empty") << QStringList{QString(), u"Pilot"_s} << QList<bool>{true, false};
        QTest::newRow("number in a real title") << QStringList{u"1 Night in Paris"_s, u"Two Days"_s} << QList<bool>{false, false};
    }

    void placeholders()
    {
        QFETCH(QStringList, names);
        QFETCH(QList<bool>, expected);

        QList<std::pair<int, QString>> episodes;
        for (qsizetype i = 0; i < names.size(); ++i) {
            episodes.append({int(i) + 1, names.at(i)});
        }
        QCOMPARE(Titles::placeholderFlags(episodes), expected);
    }
};

QTEST_GUILESS_MAIN(TitlesTest)
#include "titlestest.moc"
