// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

#include "filelistmodel.h"

#include <QDirIterator>
#include <QFileInfo>
#include <QMimeDatabase>

#include <KFormat>
#include <KLocalizedString>

#include "nameformatter.h"
#include "settings.h"
#include "subtitles.h"

#include <algorithm>

using namespace Qt::Literals::StringLiterals;

FileListModel::FileListModel(QObject *parent)
    : QAbstractListModel(parent)
{
    connect(Settings::instance(), &Settings::namingChanged, this, &FileListModel::updatePreview);
    connect(Settings::instance(), &Settings::foldersChanged, this, &FileListModel::updatePreview);
}

int FileListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_entries.size());
}

QVariant FileListModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }

    const Entry &entry = m_entries.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case FileNameRole:
        return entry.fileName;
    case FolderRole:
        return entry.folder;
    case FilePathRole:
        return entry.path;
    case SizeTextRole:
        return KFormat().formatByteSize(entry.size);
    case IconNameRole:
        return entry.iconName;
    case TitleRole:
        return entry.parsed.title;
    case YearRole:
        return entry.parsed.year;
    case SeasonRole:
        return entry.parsed.season;
    case EpisodeRole:
        return entry.parsed.episode;
    case LastEpisodeRole:
        return entry.parsed.lastEpisode;
    case AbsoluteEpisodeRole:
        return entry.parsed.absoluteEpisode;
    case ReleaseGroupRole:
        return entry.parsed.releaseGroup;
    case ResolutionRole:
        return entry.parsed.resolution;
    case MatchStateRole:
        return entry.match.state;
    case MatchedTitleRole:
        return entry.match.title;
    case MatchedYearRole:
        return entry.match.year;
    case EpisodeTitleRole:
        return entry.match.episodeTitle;
    case IsAnimeRole:
        return entry.match.isAnime;
    case MatchedSeasonRole:
        return entry.match.season;
    case MatchedEpisodeRole:
        return entry.match.episode;
    case NewNameRole:
        return entry.newName;
    case NewPathRole:
        return entry.newPath;
    case MovePathRole:
        return entry.movePath;
    case MoveFolderRole:
        return QFileInfo(entry.movePath).path();
    case MovePreviewStateRole:
        return entry.movePreview;
    case FolderNoteRole:
        if (!entry.folderFrom.isEmpty() && QFileInfo::exists(entry.folderTo)) {
            return i18n("Can't rename its folder: a folder “%1” already exists, and folders are never merged", QFileInfo(entry.folderTo).fileName());
        } else if (!entry.folderFrom.isEmpty()) {
            return i18n("Renames its folder “%1” to “%2”", QFileInfo(entry.folderFrom).fileName(), QFileInfo(entry.folderTo).fileName());
        } else if (!entry.folderTo.isEmpty() && entry.newPath != entry.path) {
            return i18n("Goes into a new folder “%1”", QFileInfo(entry.folderTo).fileName());
        }
        return QString();
    case SubtitlesRole: {
        QVariantList list;
        for (const Subtitle &sub : entry.subtitles) {
            list.append(QVariantMap{
                {u"name"_s, QFileInfo(sub.path).fileName()},
                {u"label"_s, QString(sub.tag + u'.' + sub.extension).mid(1)}, // "en.forced.srt"
                {u"newName"_s, QFileInfo(sub.newPath).fileName()},
                {u"renameOk"_s, sub.preview != Clash && sub.preview != AlreadyExists},
                {u"moveOk"_s, sub.movePreview != Clash && sub.movePreview != AlreadyExists},
            });
        }
        return list;
    }
    case MovesToLibraryRole:
        return !entry.movePath.isEmpty() && entry.movePath != entry.newPath;
    case PreviewStateRole:
        return entry.preview;
    }
    return {};
}

QHash<int, QByteArray> FileListModel::roleNames() const
{
    return {
        {FileNameRole, "fileName"},
        {FolderRole, "folder"},
        {FilePathRole, "filePath"},
        {SizeTextRole, "sizeText"},
        {IconNameRole, "iconName"},
        {TitleRole, "title"},
        {YearRole, "year"},
        {SeasonRole, "season"},
        {EpisodeRole, "episode"},
        {LastEpisodeRole, "lastEpisode"},
        {AbsoluteEpisodeRole, "absoluteEpisode"},
        {ReleaseGroupRole, "releaseGroup"},
        {ResolutionRole, "resolution"},
        {MatchStateRole, "matchState"},
        {MatchedTitleRole, "matchedTitle"},
        {MatchedYearRole, "matchedYear"},
        {EpisodeTitleRole, "episodeTitle"},
        {IsAnimeRole, "isAnime"},
        {MatchedSeasonRole, "matchedSeason"},
        {MatchedEpisodeRole, "matchedEpisode"},
        {NewNameRole, "newName"},
        {NewPathRole, "newPath"},
        {MovePathRole, "movePath"},
        {MoveFolderRole, "moveFolder"},
        {MovePreviewStateRole, "movePreviewState"},
        {MovesToLibraryRole, "movesToLibrary"},
        {SubtitlesRole, "subtitles"},
        {FolderNoteRole, "folderNote"},
        {PreviewStateRole, "previewState"},
    };
}

void FileListModel::collectFile(const QFileInfo &info, QList<Entry> &out, QSet<QString> &seen) const
{
    static const QMimeDatabase mimeDb;

    // Going by extension is good enough here and avoids opening every file.
    const QMimeType mime = mimeDb.mimeTypeForFile(info, QMimeDatabase::MatchExtension);
    if (!mime.name().startsWith("video/"_L1)) {
        return;
    }

    // Canonical path, so a file can't be added twice via a symlink or "..".
    const QString path = info.canonicalFilePath();
    if (path.isEmpty() || m_paths.contains(path) || seen.contains(path)) {
        return;
    }
    seen.insert(path);

    // For symlinks, show the target: that's the file a rename would touch.
    const QFileInfo realFile(path);

    out.append(Entry{
        .path = path,
        .fileName = realFile.fileName(),
        .folder = realFile.absolutePath(),
        .size = realFile.size(),
        .iconName = mime.iconName(),
        .parsed = FilenameParser::parse(realFile.fileName()),
    });

    const QList<Subtitles::Found> found = Subtitles::findFor(path);
    for (const auto &sub : found) {
        out.last().subtitles.append({sub.path, sub.tag, sub.extension});
    }
}

int FileListModel::addUrls(const QList<QUrl> &urls)
{
    QList<Entry> newEntries;
    QSet<QString> seen;

    for (const QUrl &url : urls) {
        if (!url.isLocalFile()) {
            continue; // network locations aren't supported (yet)
        }

        const QFileInfo info(url.toLocalFile());
        if (info.isDir()) {
            QDirIterator it(info.absoluteFilePath(), QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                collectFile(it.nextFileInfo(), newEntries, seen);
            }
        } else if (info.isFile()) {
            collectFile(info, newEntries, seen);
        }
    }

    if (newEntries.isEmpty()) {
        return 0;
    }

    // Keeps episodes of one folder together.
    std::ranges::sort(newEntries, [](const Entry &a, const Entry &b) {
        return QString::localeAwareCompare(a.path, b.path) < 0;
    });

    const int first = static_cast<int>(m_entries.size());
    beginInsertRows({}, first, first + static_cast<int>(newEntries.size()) - 1);
    for (const Entry &entry : std::as_const(newEntries)) {
        m_paths.insert(entry.path);
        m_entries.append(entry);
    }
    endInsertRows();
    Q_EMIT countChanged();
    updatePreview();

    return static_cast<int>(newEntries.size());
}

void FileListModel::remove(int row)
{
    if (row < 0 || row >= m_entries.size()) {
        return;
    }
    beginRemoveRows({}, row, row);
    m_paths.remove(m_entries.at(row).path);
    m_entries.removeAt(row);
    endRemoveRows();
    Q_EMIT countChanged();
    updatePreview(); // removing a file can resolve a clash
}

void FileListModel::clear()
{
    if (m_entries.isEmpty()) {
        return;
    }
    beginResetModel();
    m_entries.clear();
    m_paths.clear();
    endResetModel();
    Q_EMIT countChanged();
    Q_EMIT previewChanged();
}

QList<FileListModel::MatchRequest> FileListModel::allFiles() const
{
    QList<MatchRequest> result;
    for (const Entry &entry : m_entries) {
        result.append({entry.path, entry.parsed});
    }
    return result;
}

QList<FileListModel::MatchRequest> FileListModel::unmatchedFiles() const
{
    QList<MatchRequest> result;
    for (const Entry &entry : m_entries) {
        if (entry.match.state != Matched && entry.match.state != Searching) {
            result.append({entry.path, entry.parsed});
        }
    }
    return result;
}

QList<std::pair<FileListModel::MatchRequest, FileListModel::Match>> FileListModel::matchedFiles() const
{
    QList<std::pair<MatchRequest, Match>> result;
    for (const Entry &entry : m_entries) {
        if (entry.match.state == Matched) {
            result.append({{entry.path, entry.parsed}, entry.match});
        }
    }
    return result;
}

void FileListModel::setMatch(const QString &path, const Match &match)
{
    for (qsizetype row = 0; row < m_entries.size(); ++row) {
        if (m_entries[row].path == path) {
            m_entries[row].match = match;
            const QModelIndex changed = index(static_cast<int>(row));
            Q_EMIT dataChanged(changed, changed, {MatchStateRole, MatchedTitleRole, MatchedYearRole, EpisodeTitleRole, IsAnimeRole, MatchedSeasonRole, MatchedEpisodeRole});
            updatePreview();
            return;
        }
    }
}

void FileListModel::updatePreview()
{
    const Settings *settings = Settings::instance();
    const NamePatterns patterns = settings->patterns();

    // Two outcomes per file: "Rename" (same folder, or its own movie folder)
    // and "Rename and Move" (into the library, using the pattern's folders).
    QHash<QString, int> renameTargets; // path -> how many files want it
    QHash<QString, int> moveTargets;
    for (Entry &entry : m_entries) {
        entry.newName.clear();
        entry.newPath.clear();
        entry.movePath.clear();
        if (entry.match.state != Matched) {
            continue;
        }
        const bool converted = entry.match.season >= 0 && entry.match.episode >= 0;
        const NameInfo info{
            .title = entry.match.title,
            .year = entry.match.year,
            .season = converted ? entry.match.season : entry.parsed.season,
            .episode = converted ? entry.match.episode : entry.parsed.episode,
            .lastEpisode = entry.parsed.lastEpisode,
            .absoluteEpisode = converted ? -1 : entry.parsed.absoluteEpisode,
            .episodeTitle = entry.match.episodeTitle,
            .extension = QFileInfo(entry.path).suffix(),
        };
        const QString relativePath = NameFormatter::newRelativePath(info, patterns);
        if (relativePath.isEmpty()) {
            continue;
        }

        entry.newName = relativePath.section(u'/', -1);
        entry.newPath = entry.folder + u'/' + entry.newName;
        entry.folderFrom.clear();
        entry.folderTo.clear();

        // "Give each movie its own folder" only affects "Rename".
        if (settings->movieFolders() && !entry.parsed.isEpisode()) {
            const QString folderName = relativePath.contains(u'/') ? relativePath.section(u'/', 0, 0) : QFileInfo(entry.newName).completeBaseName();
            if (!entry.ownFolder.has_value()) {
                entry.ownFolder = isOwnFolder(entry);
            }
            if (*entry.ownFolder) {
                const QString renamedFolder = QFileInfo(entry.folder).path() + u'/' + folderName;
                if (renamedFolder != entry.folder) {
                    entry.folderFrom = entry.folder;
                    entry.folderTo = renamedFolder;
                }
                entry.newPath = renamedFolder + u'/' + entry.newName;
            } else {
                entry.folderTo = entry.folder + u'/' + folderName;
                entry.newPath = entry.folderTo + u'/' + entry.newName;
            }
        }
        ++renameTargets[entry.newPath];

        // No library folder for this kind of video: same as "Rename".
        const QString library = settings->libraryFolderFor(entry.parsed.isEpisode(), entry.match.isAnime);
        entry.movePath = library.isEmpty() ? entry.newPath : QDir::cleanPath(library + u'/' + relativePath);
        ++moveTargets[entry.movePath];

        // "Movie (2010).en.srt", next to wherever the video goes
        auto subtitlePath = [](const QString &videoPath, const Subtitle &sub) {
            const QFileInfo video(videoPath);
            return video.path() + u'/' + video.completeBaseName() + sub.tag + u'.' + sub.extension;
        };
        for (Subtitle &sub : entry.subtitles) {
            sub.newPath = subtitlePath(entry.newPath, sub);
            sub.movePath = subtitlePath(entry.movePath, sub);
            ++renameTargets[sub.newPath];
            ++moveTargets[sub.movePath];
        }
    }

    auto stateFor = [](const Entry &entry, const QString &target, const QHash<QString, int> &targets) {
        if (target.isEmpty()) {
            return NoNewName;
        } else if (target == entry.path) {
            return Unchanged;
        } else if (targets.value(target) > 1) {
            return Clash;
        } else if (QFileInfo::exists(target) && QFileInfo(target).canonicalFilePath() != entry.path) {
            // (a case-only rename of the same file is fine)
            return AlreadyExists;
        }
        return WillRename;
    };
    auto subtitleState = [](const Subtitle &sub, const QString &target, const QHash<QString, int> &targets) {
        if (target.isEmpty()) {
            return NoNewName;
        } else if (target == sub.path) {
            return Unchanged;
        } else if (targets.value(target) > 1) {
            return Clash;
        } else if (QFileInfo::exists(target) && QFileInfo(target).canonicalFilePath() != QFileInfo(sub.path).canonicalFilePath()) {
            return AlreadyExists;
        }
        return WillRename;
    };
    auto isProblem = [](PreviewState state) {
        return state == Clash || state == AlreadyExists;
    };
    for (Entry &entry : m_entries) {
        entry.preview = stateFor(entry, entry.newPath, renameTargets);
        entry.movePreview = stateFor(entry, entry.movePath, moveTargets);
        // Never merge folders.
        if (!entry.folderFrom.isEmpty() && QFileInfo::exists(entry.folderTo) && entry.preview == WillRename) {
            entry.preview = AlreadyExists;
        }

        // A video and its subtitles move together or not at all.
        bool subtitleProblem = false;
        bool subtitleMoveProblem = false;
        for (Subtitle &sub : entry.subtitles) {
            sub.preview = subtitleState(sub, sub.newPath, renameTargets);
            sub.movePreview = subtitleState(sub, sub.movePath, moveTargets);
            subtitleProblem |= isProblem(sub.preview);
            subtitleMoveProblem |= isProblem(sub.movePreview);
        }
        if (subtitleProblem && (entry.preview == WillRename || entry.preview == Unchanged)) {
            entry.preview = SubtitleConflict;
        }
        if (subtitleMoveProblem && (entry.movePreview == WillRename || entry.movePreview == Unchanged)) {
            entry.movePreview = SubtitleConflict;
        }
    }

    if (!m_entries.isEmpty()) {
        Q_EMIT dataChanged(index(0),
                           index(static_cast<int>(m_entries.size()) - 1),
                           {NewNameRole, NewPathRole, PreviewStateRole, MovePathRole, MoveFolderRole, MovePreviewStateRole, MovesToLibraryRole, SubtitlesRole, FolderNoteRole});
    }
    Q_EMIT previewChanged();
}

int FileListModel::renameCount() const
{
    return static_cast<int>(std::ranges::count(m_entries, WillRename, &Entry::preview));
}

int FileListModel::problemCount() const
{
    return static_cast<int>(std::ranges::count_if(m_entries, [](const Entry &entry) {
        return entry.preview == Clash || entry.preview == AlreadyExists || entry.preview == SubtitleConflict;
    }));
}

int FileListModel::moveCount() const
{
    return static_cast<int>(std::ranges::count(m_entries, WillRename, &Entry::movePreview));
}

int FileListModel::moveProblemCount() const
{
    return static_cast<int>(std::ranges::count_if(m_entries, [](const Entry &entry) {
        return entry.movePreview == Clash || entry.movePreview == AlreadyExists || entry.movePreview == SubtitleConflict;
    }));
}

int FileListModel::libraryCount() const
{
    return static_cast<int>(std::ranges::count_if(m_entries, [](const Entry &entry) {
        return entry.movePreview == WillRename && entry.movePath != entry.newPath;
    }));
}

int FileListModel::subtitleCount() const
{
    int count = 0;
    for (const Entry &entry : m_entries) {
        if (entry.preview == WillRename) {
            count += static_cast<int>(std::ranges::count(entry.subtitles, WillRename, &Subtitle::preview));
        }
    }
    return count;
}

int FileListModel::subtitleMoveCount() const
{
    int count = 0;
    for (const Entry &entry : m_entries) {
        if (entry.movePreview == WillRename) {
            count += static_cast<int>(std::ranges::count(entry.subtitles, WillRename, &Subtitle::movePreview));
        }
    }
    return count;
}

QList<FileListModel::Move> FileListModel::plannedMoves(bool moveToLibrary) const
{
    QList<Move> moves;
    for (const Entry &entry : m_entries) {
        if (moveToLibrary && entry.movePreview == WillRename) {
            moves.append({entry.path, entry.movePath});
            for (const Subtitle &sub : entry.subtitles) {
                if (sub.movePreview == WillRename) {
                    moves.append({sub.path, sub.movePath, true});
                }
            }
        } else if (!moveToLibrary && entry.preview == WillRename) {
            if (entry.folderFrom.isEmpty()) {
                moves.append({entry.path, entry.newPath});
                for (const Subtitle &sub : entry.subtitles) {
                    if (sub.preview == WillRename) {
                        moves.append({sub.path, sub.newPath, true});
                    }
                }
                continue;
            }
            // Rename the files inside the old folder first, then the folder.
            auto insideOldFolder = [&entry](const QString &path) {
                return entry.folderFrom + path.mid(entry.folderTo.size());
            };
            bool fileMoves = false;
            const QString videoStep = insideOldFolder(entry.newPath);
            if (videoStep != entry.path) {
                moves.append({entry.path, videoStep});
                fileMoves = true;
            }
            for (const Subtitle &sub : entry.subtitles) {
                const QString subStep = insideOldFolder(sub.newPath);
                if (sub.preview == WillRename && subStep != sub.path) {
                    moves.append({sub.path, subStep, fileMoves});
                }
            }
            moves.append({entry.folderFrom, entry.folderTo, fileMoves, true});
        }
    }
    return moves;
}

void FileListModel::applyMoves(const QList<Move> &moves)
{
    for (const Move &move : moves) {
        if (move.folder) {
            const QString prefix = move.from + u'/';
            auto update = [&](QString &path) {
                if (path.startsWith(prefix)) {
                    path = move.to + u'/' + path.mid(prefix.size());
                    return true;
                }
                return false;
            };
            for (qsizetype row = 0; row < m_entries.size(); ++row) {
                Entry &entry = m_entries[row];
                const QString oldPath = entry.path;
                if (update(entry.path)) {
                    m_paths.remove(oldPath);
                    m_paths.insert(entry.path);
                    entry.folder = QFileInfo(entry.path).absolutePath();
                    entry.ownFolder.reset();
                    const QModelIndex changed = index(static_cast<int>(row));
                    Q_EMIT dataChanged(changed, changed, {FolderRole, FilePathRole});
                }
                for (Subtitle &sub : entry.subtitles) {
                    update(sub.path);
                }
            }
            continue;
        }
        if (m_paths.contains(move.to)) {
            continue; // shouldn't happen, but never list one file twice
        }
        for (qsizetype row = 0; row < m_entries.size(); ++row) {
            Entry &entry = m_entries[row];
            const auto sub = std::ranges::find(entry.subtitles, move.from, &Subtitle::path);
            if (sub != entry.subtitles.end()) {
                sub->path = move.to;
                break;
            }
            if (entry.path != move.from) {
                continue;
            }
            const QFileInfo info(move.to);
            entry.ownFolder.reset(); // its surroundings changed
            m_paths.remove(entry.path);
            entry.path = move.to;
            entry.fileName = info.fileName();
            entry.folder = info.absolutePath();
            m_paths.insert(entry.path);
            const QModelIndex changed = index(static_cast<int>(row));
            Q_EMIT dataChanged(changed, changed, {FileNameRole, FolderRole, FilePathRole});
            break;
        }
    }
    updatePreview();
}

int FileListModel::nextUnmatched(int afterRow) const
{
    for (qsizetype row = afterRow + 1; row < m_entries.size(); ++row) {
        if (m_entries.at(row).match.state == NotFound) {
            return static_cast<int>(row);
        }
    }
    return -1;
}

QVariantMap FileListModel::fileAt(int row) const
{
    if (row < 0 || row >= m_entries.size()) {
        return {};
    }
    const Entry &entry = m_entries.at(row);
    return {
        {u"filePath"_s, entry.path},
        {u"fileName"_s, entry.fileName},
        {u"title"_s, entry.parsed.title},
        {u"episode"_s, entry.parsed.episode},
        {u"absoluteEpisode"_s, entry.parsed.absoluteEpisode},
    };
}

bool FileListModel::isOwnFolder(const Entry &entry) const
{
    const QDir folder(entry.folder);

    if (folder.isRoot() || QDir::cleanPath(entry.folder) == QDir::homePath()) {
        return false;
    }

    // Must be named after the movie, so "Downloads" etc. never qualify.
    auto simplify = [](const QString &text) {
        QString result;
        for (const QChar c : text.toLower()) {
            if (c.isLetterOrNumber()) {
                result.append(c);
            }
        }
        return result;
    };
    const QString folderTitle = simplify(FilenameParser::parse(folder.dirName()).title);
    if (folderTitle.isEmpty() || (folderTitle != simplify(entry.parsed.title) && folderTitle != simplify(entry.match.title))) {
        return false;
    }

    // ...and hold no other video (samples don't count).
    static const QMimeDatabase mimeDb;
    const QFileInfoList files = folder.entryInfoList(QDir::Files);
    for (const QFileInfo &file : files) {
        if (file.absoluteFilePath() == entry.path || file.fileName().contains("sample"_L1, Qt::CaseInsensitive)) {
            continue;
        }
        if (mimeDb.mimeTypeForFile(file, QMimeDatabase::MatchExtension).name().startsWith("video/"_L1)) {
            return false;
        }
    }
    return true;
}
