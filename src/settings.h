// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#pragma once

#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QtQmlIntegration/qqmlintegration.h>

class QQmlEngine;
class QJSEngine;

#include "nameformatter.h"

/// Stored in ~/.config/kinoko/kinoko.ini. QML singleton "Settings".
class Settings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    /// A TMDB key the user pasted in themselves. Empty means "use the built-in key".
    Q_PROPERTY(QString tmdbKeyOverride READ tmdbKeyOverride WRITE setTmdbKeyOverride NOTIFY tmdbKeyOverrideChanged)
    Q_PROPERTY(bool hasBuiltInTmdbKey READ hasBuiltInTmdbKey CONSTANT)

    // Naming patterns, see nameformatter.h for the placeholders.
    Q_PROPERTY(QString moviePattern READ moviePattern WRITE setMoviePattern NOTIFY namingChanged)
    Q_PROPERTY(QString episodePattern READ episodePattern WRITE setEpisodePattern NOTIFY namingChanged)
    Q_PROPERTY(QString absolutePattern READ absolutePattern WRITE setAbsolutePattern NOTIFY namingChanged)
    Q_PROPERTY(QStringList presetNames READ presetNames CONSTANT)
    /// -1 when the patterns were edited by hand.
    Q_PROPERTY(int presetIndex READ presetIndex NOTIFY namingChanged)

    // Empty = not set.
    Q_PROPERTY(QString moviesFolder READ moviesFolder WRITE setMoviesFolder NOTIFY foldersChanged)
    Q_PROPERTY(QString tvFolder READ tvFolder WRITE setTvFolder NOTIFY foldersChanged)
    Q_PROPERTY(bool movieFolders READ movieFolders WRITE setMovieFolders NOTIFY foldersChanged)
    Q_PROPERTY(bool animeSupport READ animeSupport WRITE setAnimeSupport NOTIFY foldersChanged)
    Q_PROPERTY(QString animeShowsFolder READ animeShowsFolder WRITE setAnimeShowsFolder NOTIFY foldersChanged)
    Q_PROPERTY(QString animeMoviesFolder READ animeMoviesFolder WRITE setAnimeMoviesFolder NOTIFY foldersChanged)

    /// "" = the system language, "original", or a TMDB language code like "es-ES".
    Q_PROPERTY(QString titleLanguage READ titleLanguage WRITE setTitleLanguage NOTIFY titlesChanged)
    /// For the combo box: a list of {value, text}.
    Q_PROPERTY(QVariantList titleLanguageOptions READ titleLanguageOptions CONSTANT)
    Q_PROPERTY(AnimeTitles animeTitles READ animeTitles WRITE setAnimeTitles NOTIFY titlesChanged)

public:
    enum AnimeTitles {
        SameAsOtherTitles,
        Romaji,
        English,
        Native,
    };
    Q_ENUM(AnimeTitles)

    static Settings *instance();
    static Settings *create(QQmlEngine *, QJSEngine *); // used by QML

    QString tmdbKeyOverride() const;
    void setTmdbKeyOverride(const QString &key);

    bool hasBuiltInTmdbKey() const;

    /// User override if set, else the built-in key.
    QString effectiveTmdbKey() const;

    NamePatterns patterns() const;
    QString moviePattern() const;
    QString episodePattern() const;
    QString absolutePattern() const;
    void setMoviePattern(const QString &pattern);
    void setEpisodePattern(const QString &pattern);
    void setAbsolutePattern(const QString &pattern);
    QStringList presetNames() const;
    int presetIndex() const;
    Q_INVOKABLE void applyPreset(int index);

    /// Live example for the settings page. kind: 0 movie, 1 episode, 2 absolute.
    Q_INVOKABLE QString example(const QString &pattern, int kind) const;

    QString moviesFolder() const;
    QString tvFolder() const;
    void setMoviesFolder(const QString &folder);
    void setTvFolder(const QString &folder);
    bool movieFolders() const;
    void setMovieFolders(bool enabled);
    bool animeSupport() const;
    void setAnimeSupport(bool enabled);
    QString animeShowsFolder() const;
    QString animeMoviesFolder() const;
    void setAnimeShowsFolder(const QString &folder);
    void setAnimeMoviesFolder(const QString &folder);

    QString libraryFolderFor(bool tv, bool anime) const;

    QString titleLanguage() const;
    void setTitleLanguage(const QString &language);
    QVariantList titleLanguageOptions() const;
    AnimeTitles animeTitles() const;
    void setAnimeTitles(AnimeTitles titles);
    /// The language titles are wanted in: "original" or a code, never empty.
    QString effectiveTitleLanguage() const;
    /// The language for TMDB requests (search results, plot summaries).
    QString requestLanguage() const;
    /// The desktop's language as a TMDB code, e.g. "es-ES".
    static QString systemLanguage();
    Q_INVOKABLE QString localPath(const QUrl &url) const;

Q_SIGNALS:
    void tmdbKeyOverrideChanged();
    void namingChanged();
    void foldersChanged();
    void titlesChanged();

private:
    explicit Settings(QObject *parent = nullptr);

    void save(const QString &key, const QVariant &value);

    QString m_tmdbKeyOverride;
    NamePatterns m_patterns;
    QString m_moviesFolder;
    QString m_tvFolder;
    bool m_animeSupport = false;
    bool m_movieFolders = false;
    QString m_animeShowsFolder;
    QString m_animeMoviesFolder;
    QString m_titleLanguage;
    AnimeTitles m_animeTitles = SameAsOtherTitles;
};
