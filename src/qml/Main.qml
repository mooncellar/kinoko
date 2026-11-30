// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.coreaddons as KCoreAddons
import org.kde.kirigami as Kirigami

import io.github.mooncellar.kinoko

Kirigami.ApplicationWindow {
    id: root

    title: i18nc("@title:window", "Kinoko")

    width: Kirigami.Units.gridUnit * 50
    height: Kirigami.Units.gridUnit * 32
    minimumWidth: Kirigami.Units.gridUnit * 25
    minimumHeight: Kirigami.Units.gridUnit * 20

    FileListModel {
        id: fileModel
    }

    function addUrls(urls) {
        const added = fileModel.addUrls(urls);
        if (added === 0) {
            root.showPassiveNotification(i18n("No new video files found"));
        }
    }

    Matcher {
        id: matcher
        model: fileModel
        onErrorOccurred: message => root.showPassiveNotification(message, "long")
        onFinished: (matched, total) => {
            if (fileModel.nextUnmatched(-1) >= 0) {
                root.showPassiveNotification(i18n("Matched %1 of %2 files", matched, total), "long",
                                             i18nc("@action:button", "Review Unmatched"), () => root.reviewUnmatched(-1));
            } else {
                root.showPassiveNotification(i18n("Matched %1 of %2 files", matched, total));
            }
        }
    }

    function reviewUnmatched(afterRow) {
        const row = fileModel.nextUnmatched(afterRow);
        if (row >= 0) {
            matchPicker.openFor(fileModel.fileAt(row), row, true);
        }
    }

    function startMatching() {
        if (Settings.tmdbKeyOverride === "" && !Settings.hasBuiltInTmdbKey) {
            root.openSettings();
            return;
        }
        matcher.matchAll();
    }

    Renamer {
        id: renamer
        model: fileModel

        onFinished: (renamed, failed, firstError) => {
            if (failed === 0) {
                root.showPassiveNotification(i18np("Renamed %1 file", "Renamed %1 files", renamed), "long",
                                             i18nc("@action:button", "Undo"), () => renamer.undoLast());
            } else {
                root.showPassiveNotification(i18n("Renamed %1, failed %2: %3", renamed, failed, firstError), "long",
                                             renamed > 0 ? i18nc("@action:button", "Undo") : "", () => renamer.undoLast());
            }
        }
        onUndoFinished: (restored, failed, firstError) => {
            if (failed === 0) {
                root.showPassiveNotification(i18np("Moved %1 file back", "Moved %1 files back", restored));
            } else {
                root.showPassiveNotification(i18n("Moved %1 back, %2 could not be moved back: %3", restored, failed, firstError), "long");
            }
        }
    }

    Kirigami.PromptDialog {
        id: renameConfirmation

        function describe(count, problems, subtitles) {
            let text = i18np("%1 file", "%1 files", count);
            if (subtitles > 0) {
                text = i18nc("number of videos, then number of subtitle files", "%1 (plus %2)", text,
                             i18np("%1 subtitle", "%1 subtitles", subtitles));
            }
            if (problems > 0) {
                text = i18nc("number of files, then number skipped", "%1 (%2 skipped because of a warning)", text, problems);
            }
            return text;
        }

        title: i18nc("@title:window", "Rename Files?")
        subtitle: {
            let lines = [i18n("<b>Rename:</b> new names for %1. Files stay in their folders.",
                              describe(fileModel.renameCount, fileModel.problemCount, fileModel.subtitleCount))];
            if (fileModel.libraryCount > 0) {
                lines.push(i18n("<b>Rename and Move:</b> new names for %1, and %2.",
                                describe(fileModel.moveCount, fileModel.moveProblemCount, fileModel.subtitleMoveCount),
                                i18np("1 moves into your library folders", "%1 move into your library folders", fileModel.libraryCount)));
            } else {
                lines.push(i18n("<b>Rename and Move</b> needs library folders, which you can choose in Settings."));
            }
            lines.push(i18n("You can undo either one afterwards."));
            return lines.join("<br><br>");
        }
        standardButtons: Kirigami.Dialog.NoButton
        customFooterActions: [
            Kirigami.Action {
                text: i18nc("@action:button", "Rename")
                icon.name: "edit-rename"
                enabled: fileModel.renameCount > 0
                onTriggered: {
                    renameConfirmation.close();
                    renamer.renameAll(false);
                }
            },
            Kirigami.Action {
                text: i18nc("@action:button", "Rename and Move")
                icon.name: "folder-move"
                enabled: fileModel.libraryCount > 0
                onTriggered: {
                    renameConfirmation.close();
                    renamer.renameAll(true);
                }
            },
            Kirigami.Action {
                text: i18nc("@action:button", "Cancel")
                icon.name: "dialog-cancel"
                onTriggered: renameConfirmation.close()
            }
        ]
    }

    Component {
        id: settingsPage
        SettingsPage {}
    }

    function openSettings() {
        if (!(root.pageStack.layers.currentItem instanceof SettingsPage)) {
            root.pageStack.layers.push(settingsPage);
        }
    }

    MatchPickerDialog {
        id: matchPicker
        onMatchChosen: (filePath, tv, tmdbId, title, year, isAnime, alsoForSameTitle) => matcher.useMatch(filePath, tv, tmdbId, title, year, isAnime, alsoForSameTitle)
        // let the dialog close before reopening it
        onReviewNext: afterRow => Qt.callLater(() => root.reviewUnmatched(afterRow))
    }

    Component {
        id: aboutPage
        Kirigami.AboutPage {
            aboutData: KCoreAddons.AboutData

            // TMDB's terms ask for their logo and this notice.
            footer: Controls.ToolBar {
                contentItem: RowLayout {
                    spacing: Kirigami.Units.largeSpacing

                    Image {
                        source: "qrc:/icons/tmdb-logo.svg"
                        sourceSize.height: Kirigami.Units.gridUnit
                        fillMode: Image.PreserveAspectFit
                    }
                    Controls.Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: i18n("This product uses the TMDB API but is not endorsed or certified by TMDB.")
                    }
                }
            }
        }
    }

    FileDialog {
        id: fileDialog
        title: i18nc("@title:window", "Add Files")
        fileMode: FileDialog.OpenFiles
        nameFilters: [
            i18n("Video files (*.mkv *.mp4 *.m4v *.avi *.mov *.wmv *.webm *.ts *.m2ts *.mpg *.mpeg *.flv *.ogv)"),
            i18n("All files (*)")
        ]
        onAccepted: root.addUrls(selectedFiles)
    }

    FolderDialog {
        id: folderDialog
        title: i18nc("@title:window", "Add Folder")
        onAccepted: root.addUrls([selectedFolder])
    }

    pageStack.initialPage: Kirigami.Page {
        id: filesPage

        title: i18nc("@title", "Files")
        padding: 0

        actions: [
            Kirigami.Action {
                text: matcher.running ? i18nc("@action:button", "Matching…") : i18nc("@action:button", "Match")
                icon.name: "edit-find"
                enabled: fileModel.count > 0 && !matcher.running && !renamer.running
                onTriggered: root.startMatching()
            },
            Kirigami.Action {
                text: i18nc("@action:button", "Rename…")
                icon.name: "edit-rename"
                enabled: (fileModel.renameCount > 0 || fileModel.moveCount > 0) && !matcher.running && !renamer.running
                onTriggered: renameConfirmation.open()
            },
            Kirigami.Action {
                text: i18nc("@action:button", "Add Files…")
                icon.name: "document-open"
                shortcut: StandardKey.Open
                onTriggered: fileDialog.open()
            },
            Kirigami.Action {
                text: i18nc("@action:button", "Add Folder…")
                icon.name: "folder-open"
                onTriggered: folderDialog.open()
            },
            Kirigami.Action {
                text: i18nc("@action:button", "Clear List")
                icon.name: "edit-clear-all"
                enabled: fileModel.count > 0 && !renamer.running
                onTriggered: fileModel.clear()
            },
            Kirigami.Action {
                text: renamer.undoText
                icon.name: "edit-undo"
                displayHint: Kirigami.DisplayHint.AlwaysHide
                shortcut: StandardKey.Undo
                enabled: renamer.canUndo && !renamer.running
                onTriggered: renamer.undoLast()
            },
            Kirigami.Action {
                text: i18nc("@action:button", "Settings…")
                icon.name: "configure"
                displayHint: Kirigami.DisplayHint.AlwaysHide
                shortcut: StandardKey.Preferences
                onTriggered: root.openSettings()
            },
            Kirigami.Action {
                text: i18nc("@action:button", "About Kinoko")
                icon.name: "help-about"
                displayHint: Kirigami.DisplayHint.AlwaysHide
                onTriggered: root.pageStack.layers.push(aboutPage)
            }
        ]

        Controls.ScrollView {
            anchors.fill: parent

            ListView {
                id: fileList
                model: fileModel
                clip: true

                delegate: FileDelegate {
                    onRemoveRequested: fileModel.remove(index)
                    onChangeMatchRequested: matchPicker.openFor(this)
                }

                Kirigami.PlaceholderMessage {
                    anchors.centerIn: parent
                    width: parent.width - Kirigami.Units.gridUnit * 4
                    visible: fileList.count === 0
                    icon.name: "folder-videos"
                    text: i18n("No files added yet")
                    explanation: i18n("Drag video files or folders here, or use the Add buttons in the toolbar.")

                    helpfulAction: Kirigami.Action {
                        text: i18nc("@action:button", "Add Folder…")
                        icon.name: "folder-open"
                        onTriggered: folderDialog.open()
                    }
                }
            }
        }

        footer: Controls.ToolBar {
            visible: renamer.running

            contentItem: RowLayout {
                spacing: Kirigami.Units.largeSpacing

                Controls.Label {
                    Layout.fillWidth: true
                    text: renamer.progressText
                    elide: Text.ElideMiddle
                }
                Controls.ProgressBar {
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 14
                    from: 0
                    to: 1
                    value: renamer.progress
                }
                Controls.Button {
                    text: i18nc("@action:button", "Cancel")
                    icon.name: "dialog-cancel"
                    onClicked: renamer.cancel()
                }
            }
        }

        DropArea {
            id: dropArea
            anchors.fill: parent

            onEntered: drag => drag.accepted = drag.hasUrls
            onDropped: drop => {
                if (drop.hasUrls) {
                    root.addUrls(drop.urls);
                    drop.accept(Qt.CopyAction);
                }
            }

            Rectangle {
                anchors.fill: parent
                visible: dropArea.containsDrag
                color: Qt.alpha(Kirigami.Theme.highlightColor, 0.15)
                border.color: Kirigami.Theme.highlightColor
                border.width: 2
            }
        }
    }
}
