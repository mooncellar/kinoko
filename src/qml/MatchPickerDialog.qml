// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

import io.github.mooncellar.kinoko

Kirigami.Dialog {
    id: dialog

    property string filePath
    property string fileName
    property string guessedTitle
    property bool isTv

    // stepping through unmatched files
    property bool reviewing: false
    property int row: -1

    signal matchChosen(string filePath, bool tv, int tmdbId, string title, int year, bool isAnime, bool alsoForSameTitle)
    signal reviewNext(int afterRow)

    function openFor(file, fileRow, review) {
        row = fileRow === undefined ? -1 : fileRow;
        reviewing = review === true;
        filePath = file.filePath;
        fileName = file.fileName;
        guessedTitle = file.title;
        isTv = file.episode >= 0 || file.absoluteEpisode >= 0;
        searchField.text = file.title;
        typeBox.currentIndex = isTv ? 1 : 0;
        resultList.currentIndex = -1;
        sameTitleBox.checked = true;
        open();
        runSearch();
    }

    function runSearch() {
        resultList.currentIndex = -1;
        search.search(searchField.text, typeBox.currentIndex === 1);
    }

    title: i18nc("@title:window", "Change Match")
    preferredWidth: Kirigami.Units.gridUnit * 34
    preferredHeight: Kirigami.Units.gridUnit * 30
    padding: Kirigami.Units.largeSpacing

    TmdbSearch {
        id: search
    }

    customFooterActions: [
        Kirigami.Action {
            text: i18nc("@action:button", "Use This Match")
            icon.name: "dialog-ok"
            enabled: resultList.currentIndex >= 0
            onTriggered: {
                const result = search.results[resultList.currentIndex];
                dialog.matchChosen(dialog.filePath, result.tv, result.tmdbId, result.title, result.year, result.isAnime,
                                   sameTitleBox.visible && sameTitleBox.checked);
                dialog.close();
                if (dialog.reviewing) {
                    dialog.reviewNext(dialog.row);
                }
            }
        },
        Kirigami.Action {
            text: i18nc("@action:button", "Skip")
            icon.name: "go-next-skip"
            visible: dialog.reviewing
            onTriggered: {
                dialog.close();
                dialog.reviewNext(dialog.row);
            }
        },
        Kirigami.Action {
            text: i18nc("@action:button", "Cancel")
            icon.name: "dialog-cancel"
            onTriggered: dialog.close()
        }
    ]

    ColumnLayout {
        spacing: Kirigami.Units.smallSpacing

        Controls.Label {
            Layout.fillWidth: true
            text: dialog.fileName
            elide: Text.ElideMiddle
            font.bold: true
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: dialog.reviewing
            wrapMode: Text.Wrap
            text: i18n("Kinoko couldn't match this file. Pick the right title, search for it, or skip it.")
        }

        RowLayout {
            Layout.fillWidth: true

            Kirigami.SearchField {
                id: searchField
                Layout.fillWidth: true
                autoAccept: true
                delaySearch: true
                onAccepted: dialog.runSearch()
            }

            Controls.ComboBox {
                id: typeBox
                model: [i18nc("@item:inlistbox", "Movie"), i18nc("@item:inlistbox", "TV Show")]
                onActivated: dialog.runSearch()
            }
        }

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            visible: search.suggestionText !== "" && !search.busy
            type: Kirigami.MessageType.Information
            text: search.suggestionText
        }

        Controls.ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: Kirigami.Units.gridUnit * 15

            ListView {
                id: resultList
                clip: true
                model: search.results
                currentIndex: -1

                delegate: Controls.ItemDelegate {
                    id: resultDelegate

                    required property int index
                    required property var modelData

                    width: ListView.view.width
                    highlighted: ListView.isCurrentItem
                    onClicked: resultList.currentIndex = index
                    onDoubleClicked: {
                        resultList.currentIndex = index;
                        dialog.customFooterActions[0].trigger();
                    }

                    contentItem: RowLayout {
                        spacing: Kirigami.Units.largeSpacing

                        Item {
                            Layout.preferredWidth: Kirigami.Units.gridUnit * 2.5
                            Layout.preferredHeight: Kirigami.Units.gridUnit * 3.75
                            Layout.alignment: Qt.AlignTop

                            Image {
                                id: poster
                                anchors.fill: parent
                                source: resultDelegate.modelData.posterUrl
                                fillMode: Image.PreserveAspectFit
                                asynchronous: true
                            }
                            Kirigami.Icon {
                                anchors.centerIn: parent
                                width: Kirigami.Units.iconSizes.medium
                                height: width
                                visible: poster.status !== Image.Ready
                                source: dialog.isTv ? "video-television" : "video-x-generic"
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.alignment: Qt.AlignTop
                            spacing: 0

                            Controls.Label {
                                Layout.fillWidth: true
                                font.bold: true
                                elide: Text.ElideRight
                                text: {
                                    const data = resultDelegate.modelData;
                                    const name = data.year > 0 ? i18nc("title (year)", "%1 (%2)", data.title, String(data.year)) : data.title;
                                    const kind = data.tv ? i18nc("@info kind of result", "TV Show") : i18nc("@info kind of result", "Movie");
                                    return i18nc("title · Movie or TV Show", "%1 · %2", name, kind);
                                }
                            }
                            Controls.Label {
                                Layout.fillWidth: true
                                text: resultDelegate.modelData.overview
                                wrapMode: Text.Wrap
                                maximumLineCount: 2
                                elide: Text.ElideRight
                                opacity: 0.7
                            }
                        }
                    }
                }

                Controls.BusyIndicator {
                    anchors.centerIn: parent
                    running: search.busy
                }

                Kirigami.PlaceholderMessage {
                    anchors.centerIn: parent
                    width: parent.width - Kirigami.Units.gridUnit * 4
                    visible: !search.busy && resultList.count === 0
                    icon.name: search.errorText !== "" ? "dialog-error" : "edit-find"
                    text: search.errorText !== "" ? search.errorText : i18n("No results")
                    explanation: search.errorText === "" ? i18n("Try a shorter or different title.") : ""
                }
            }
        }

        Controls.CheckBox {
            id: sameTitleBox
            Layout.fillWidth: true
            visible: typeBox.currentIndex === 1 && dialog.guessedTitle !== ""
            text: i18n("Also use for all other episodes named “%1”", dialog.guessedTitle)
        }
    }
}
