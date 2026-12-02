// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#include "titles.h"

#include <QHash>
#include <QRegularExpression>

using namespace Qt::Literals::StringLiterals;

namespace Titles
{
QString pick(const TitleInfo &info, const QString &language)
{
    if (language == original || language.isEmpty()) {
        return info.originalTitle;
    }

    auto find = [&info](auto &&accept) -> QString {
        for (const TitleTranslation &t : info.translations) {
            if (!t.title.isEmpty() && accept(t.code)) {
                return t.title;
            }
        }
        return {};
    };
    auto languageOf = [](const QString &code) {
        return code.section(u'-', 0, 0);
    };

    const QString wantedLanguage = languageOf(language);
    QString title = find([&](const QString &code) {
        return code == language;
    });
    if (title.isEmpty()) {
        title = find([&](const QString &code) {
            return languageOf(code) == wantedLanguage;
        });
    }
    // The original language usually has no translation entry of its own.
    if (title.isEmpty() && info.originalLanguage == wantedLanguage) {
        title = info.originalTitle;
    }
    if (title.isEmpty()) {
        title = find([](const QString &code) {
            return code == "en-US"_L1;
        });
    }
    if (title.isEmpty()) {
        title = find([&](const QString &code) {
            return languageOf(code) == "en"_L1;
        });
    }
    return title.isEmpty() ? info.originalTitle : title;
}

QList<bool> placeholderFlags(const QList<std::pair<int, QString>> &episodes)
{
    // The name without its episode number, or empty if it doesn't contain it.
    auto skeleton = [](int number, const QString &name) -> QString {
        const QRegularExpression numberRe(u"(?<!\\d)0*%1(?!\\d)"_s.arg(number));
        if (number < 0 || !numberRe.match(name).hasMatch()) {
            return {};
        }
        QString rest = name;
        rest.remove(numberRe);
        rest = rest.simplified();
        // real titles are longer than "Episode" / "Folge" / "Atala ."
        if (rest.split(u' ', Qt::SkipEmptyParts).size() > 3) {
            return {};
        }
        return rest.toLower();
    };

    QList<QString> skeletons;
    QHash<QString, int> counts;
    for (const auto &[number, name] : episodes) {
        const QString s = skeleton(number, name);
        skeletons.append(s);
        if (!s.isEmpty()) {
            ++counts[s];
        }
    }

    QList<bool> flags;
    for (qsizetype i = 0; i < episodes.size(); ++i) {
        const QString &s = skeletons.at(i);
        flags.append(episodes.at(i).second.trimmed().isEmpty() || (!s.isEmpty() && counts.value(s) >= 2));
    }
    return flags;
}
}
