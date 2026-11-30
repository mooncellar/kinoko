// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigami.delegates as Delegates

import io.github.mooncellar.kinoko

// One row of the file list; properties come from FileListModel's roles.
Controls.ItemDelegate {
    id: delegate

    required property int index
    required property string fileName
    required property string filePath
    required property string folder
    required property string sizeText
    required property string iconName
    // parsed from the file name (-1 / "" if unknown)
    required property string title
    required property int year
    required property int season
    required property int episode
    required property int lastEpisode
    required property int absoluteEpisode
    required property string releaseGroup
    required property string resolution
    // from TMDB
    required property int matchState
    required property string matchedTitle
    required property int matchedYear
    required property string episodeTitle
    required property bool isAnime
    required property int matchedSeason
    required property int matchedEpisode
    // preview
    required property string newName
    required property string newPath
    required property string movePath
    required property string moveFolder
    required property int movePreviewState
    required property bool movesToLibrary
    required property string folderNote
    required property var subtitles // [{name, label, newName, renameOk, moveOk}]
    required property int previewState

    signal removeRequested()
    signal changeMatchRequested()

    onClicked: changeMatchRequested()

    readonly property string episodeCode: {
        if (episode < 0) {
            return "";
        }
        const pad = n => String(n).padStart(2, "0");
        let code = "S" + pad(season) + "E" + pad(episode);
        if (lastEpisode >= 0) {
            code += "-E" + pad(lastEpisode);
        }
        return code;
    }

    // Pass numbers as strings, or i18n() formats 1968 as "1,968".
    function withYear(name, year) {
        return year > 0 ? i18nc("title (year)", "%1 (%2)", name, String(year)) : name;
    }

    readonly property string guessText: {
        let parts = [];
        if (title !== "") {
            parts.push(withYear(title, year));
        }
        if (episodeCode !== "") {
            parts.push(episodeCode);
        } else if (absoluteEpisode >= 0) {
            parts.push(i18n("Episode %1", String(absoluteEpisode)));
        }
        if (resolution !== "") {
            parts.push(resolution);
        }
        if (releaseGroup !== "") {
            parts.push(releaseGroup);
        }
        return parts.length > 0 ? parts.join(" · ") : i18n("Could not read anything from this name");
    }

    readonly property string matchText: {
        switch (matchState) {
        case FileListModel.Searching:
            return i18n("Searching TMDB…");
        case FileListModel.NotFound:
            return i18n("No match found on TMDB");
        case FileListModel.Failed:
            return i18n("Could not look this up on TMDB");
        case FileListModel.Matched: {
            let parts = [withYear(matchedTitle, matchedYear)];
            if (matchedSeason >= 0 && matchedEpisode >= 0) {
                const pad = n => String(n).padStart(2, "0");
                parts.push("S" + pad(matchedSeason) + "E" + pad(matchedEpisode));
            } else if (episodeCode !== "") {
                parts.push(episodeCode);
            }
            if (episodeTitle !== "") {
                parts.push(episodeTitle);
            }
            if (isAnime && Settings.animeSupport) {
                parts.push(i18nc("@info tag shown after a match", "Anime"));
            }
            return parts.join(" · ");
        }
        }
        return "";
    }

    readonly property bool previewOk: previewState !== FileListModel.Clash && previewState !== FileListModel.AlreadyExists
                                      && previewState !== FileListModel.SubtitleConflict

    readonly property bool moveOk: movePreviewState !== FileListModel.Clash && movePreviewState !== FileListModel.AlreadyExists
                                   && movePreviewState !== FileListModel.SubtitleConflict

    readonly property string moveText: {
        switch (movePreviewState) {
        case FileListModel.Unchanged:
            return i18n("Already in the right library folder");
        case FileListModel.Clash:
            return i18n("Moves to: %1 (another file in the list would go there too)", moveFolder);
        case FileListModel.AlreadyExists:
            return i18n("Moves to: %1 (a different file with this name is already there)", moveFolder);
        case FileListModel.SubtitleConflict:
            return i18n("Moves to: %1 (a subtitle would clash with another file there)", moveFolder);
        }
        return i18n("Moves to: %1", moveFolder);
    }

    readonly property string previewText: {
        switch (previewState) {
        case FileListModel.WillRename:
            return newName;
        case FileListModel.Unchanged:
            return i18n("%1 (already named correctly)", newName);
        case FileListModel.Clash:
            return i18n("%1 (another file in the list would get this name too)", newName);
        case FileListModel.AlreadyExists:
            return i18n("%1 (a different file with this name already exists)", newName);
        case FileListModel.SubtitleConflict:
            return i18n("%1 (one of its subtitles would clash with another file)", newName);
        }
        return "";
    }

    readonly property string matchIcon: {
        switch (matchState) {
        case FileListModel.Searching:
            return "view-refresh";
        case FileListModel.Matched:
            return "checkmark";
        case FileListModel.NotFound:
            return "dialog-warning";
        case FileListModel.Failed:
            return "dialog-error";
        }
        return "";
    }

    width: ListView.view.width

    contentItem: RowLayout {
        spacing: Kirigami.Units.smallSpacing

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0

            Delegates.IconTitleSubtitle {
                id: titleSubtitle
                Layout.fillWidth: true
                icon.name: delegate.iconName
                title: delegate.fileName
                subtitle: delegate.guessText
            }

            RowLayout {
                id: matchRow
                visible: delegate.matchState !== FileListModel.NotMatched
                Layout.leftMargin: titleSubtitle.icon.width + Kirigami.Units.largeSpacing
                spacing: Kirigami.Units.smallSpacing

                Kirigami.Icon {
                    source: delegate.matchIcon
                    Layout.preferredWidth: Kirigami.Units.iconSizes.small
                    Layout.preferredHeight: Kirigami.Units.iconSizes.small
                }
                Controls.Label {
                    Layout.fillWidth: true
                    text: delegate.matchText
                    elide: Text.ElideRight
                }
            }

            RowLayout {
                visible: delegate.previewState !== FileListModel.NoNewName
                Layout.leftMargin: matchRow.Layout.leftMargin
                spacing: Kirigami.Units.smallSpacing

                Kirigami.Icon {
                    source: delegate.previewOk ? "go-next" : "data-warning"
                    Layout.preferredWidth: Kirigami.Units.iconSizes.small
                    Layout.preferredHeight: Kirigami.Units.iconSizes.small
                }
                Controls.Label {
                    Layout.fillWidth: true
                    elide: Text.ElideMiddle
                    font.bold: delegate.previewState === FileListModel.WillRename
                    color: delegate.previewOk ? Kirigami.Theme.textColor : Kirigami.Theme.negativeTextColor
                    text: delegate.previewText
                }
            }

            RowLayout {
                visible: delegate.folderNote !== "" && delegate.previewState !== FileListModel.NoNewName
                Layout.leftMargin: matchRow.Layout.leftMargin
                spacing: Kirigami.Units.smallSpacing

                Kirigami.Icon {
                    source: "folder"
                    Layout.preferredWidth: Kirigami.Units.iconSizes.small
                    Layout.preferredHeight: Kirigami.Units.iconSizes.small
                }
                Controls.Label {
                    Layout.fillWidth: true
                    elide: Text.ElideMiddle
                    opacity: 0.7
                    text: delegate.folderNote
                }
            }

            RowLayout {
                visible: delegate.movesToLibrary
                Layout.leftMargin: matchRow.Layout.leftMargin
                spacing: Kirigami.Units.smallSpacing

                Kirigami.Icon {
                    source: delegate.moveOk ? "folder-move" : "data-warning"
                    Layout.preferredWidth: Kirigami.Units.iconSizes.small
                    Layout.preferredHeight: Kirigami.Units.iconSizes.small
                }
                Controls.Label {
                    Layout.fillWidth: true
                    elide: Text.ElideMiddle
                    opacity: delegate.moveOk ? 0.7 : 1
                    color: delegate.moveOk ? Kirigami.Theme.textColor : Kirigami.Theme.negativeTextColor
                    text: delegate.moveText
                }
            }

            RowLayout {
                visible: delegate.subtitles.length > 0
                Layout.leftMargin: matchRow.Layout.leftMargin
                spacing: Kirigami.Units.smallSpacing

                readonly property bool allOk: delegate.subtitles.every(sub => sub.renameOk && sub.moveOk)

                Kirigami.Icon {
                    source: parent.allOk ? "text-x-generic" : "data-warning"
                    Layout.preferredWidth: Kirigami.Units.iconSizes.small
                    Layout.preferredHeight: Kirigami.Units.iconSizes.small
                }
                Controls.Label {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    opacity: parent.allOk ? 0.7 : 1
                    color: parent.allOk ? Kirigami.Theme.textColor : Kirigami.Theme.negativeTextColor
                    text: {
                        const names = delegate.subtitles.map(sub => {
                            const name = sub.label;
                            const ok = sub.renameOk && sub.moveOk;
                            return ok ? name : i18nc("subtitle file name with a problem", "%1 (clash)", name);
                        });
                        return i18np("Subtitle: %2", "Subtitles: %2", names.length, names.join(", "));
                    }
                }
            }
        }

        Controls.ToolButton {
            icon.name: "document-edit"
            text: i18nc("@action:button", "Change match…")
            display: Controls.AbstractButton.IconOnly
            onClicked: delegate.changeMatchRequested()

            Controls.ToolTip.text: text
            Controls.ToolTip.visible: hovered
            Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
        }

        Controls.ToolButton {
            icon.name: "list-remove"
            text: i18nc("@action:button", "Remove from list")
            display: Controls.AbstractButton.IconOnly
            onClicked: delegate.removeRequested()

            Controls.ToolTip.text: text
            Controls.ToolTip.visible: hovered
            Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
        }
    }

    Controls.ToolTip.text: {
        const now = i18nc("folder · file size", "%1 · %2", delegate.folder, delegate.sizeText);
        if (delegate.newPath === "") {
            return now;
        }
        let text = i18nc("@info:tooltip", "Now: %1\nRename: %2", now, delegate.newPath);
        if (delegate.movePath !== delegate.newPath) {
            text += "\n" + i18nc("@info:tooltip", "Rename and Move: %1", delegate.movePath);
        }
        return text;
    }
    Controls.ToolTip.visible: hovered
    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
}
