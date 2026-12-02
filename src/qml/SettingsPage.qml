// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 mooncellar

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

import io.github.mooncellar.kinoko

// Changes apply immediately.
Kirigami.ScrollablePage {
    id: page

    title: i18nc("@title", "Settings")

    component PatternField: ColumnLayout {
        id: patternField

        property alias text: field.text
        property int exampleKind
        signal edited(string text)

        spacing: Kirigami.Units.smallSpacing
        Layout.fillWidth: true

        Controls.TextField {
            id: field
            Layout.fillWidth: true
            font.family: "monospace"
            onTextEdited: patternField.edited(text)
        }
        Controls.Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            font: Kirigami.Theme.smallFont
            opacity: 0.7
            text: {
                const example = Settings.example(field.text, patternField.exampleKind);
                return example !== "" ? i18nc("@info example file name", "Example: %1", example) : i18n("This pattern gives an empty name");
            }
        }
    }

    component FolderField: RowLayout {
        id: folderField

        property string folder
        property string dialogTitle
        property string emptyText: i18nc("@info:placeholder", "Not set: files stay where they are")
        signal chosen(string folder)

        Layout.fillWidth: true

        Controls.TextField {
            Layout.fillWidth: true
            readOnly: true
            text: folderField.folder
            placeholderText: folderField.emptyText
        }
        Controls.Button {
            text: i18nc("@action:button", "Choose…")
            icon.name: "document-open-folder"
            onClicked: folderDialog.open()
        }
        Controls.ToolButton {
            icon.name: "edit-clear"
            text: i18nc("@action:button", "Clear")
            display: Controls.AbstractButton.IconOnly
            enabled: folderField.folder !== ""
            onClicked: folderField.chosen("")

            Controls.ToolTip.text: text
            Controls.ToolTip.visible: hovered
            Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
        }
        FolderDialog {
            id: folderDialog
            title: folderField.dialogTitle
            onAccepted: folderField.chosen(Settings.localPath(selectedFolder))
        }
    }

    Kirigami.FormLayout {
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: i18nc("@title:group", "Titles")
        }

        Controls.ComboBox {
            Kirigami.FormData.label: i18nc("@label:listbox", "Title language:")
            model: Settings.titleLanguageOptions
            textRole: "text"
            valueRole: "value"
            currentIndex: count > 0 ? indexOfValue(Settings.titleLanguage) : -1
            onActivated: Settings.titleLanguage = currentValue
        }

        Controls.ComboBox {
            Kirigami.FormData.label: i18nc("@label:listbox", "Anime titles:")
            model: [
                { value: Settings.SameAsOtherTitles, text: i18nc("@item:inlistbox anime titles", "Same as other titles") },
                { value: Settings.Romaji, text: i18nc("@item:inlistbox anime titles", "Romaji (Sousou no Frieren)") },
                { value: Settings.English, text: i18nc("@item:inlistbox anime titles", "English (Frieren: Beyond Journey's End)") },
                { value: Settings.Native, text: i18nc("@item:inlistbox anime titles", "Japanese (葬送のフリーレン)") },
            ]
            textRole: "text"
            valueRole: "value"
            currentIndex: count > 0 ? indexOfValue(Settings.animeTitles) : -1
            onActivated: Settings.animeTitles = currentValue
        }

        Controls.Label {
            Layout.fillWidth: true
            Layout.maximumWidth: Kirigami.Units.gridUnit * 30
            wrapMode: Text.Wrap
            font: Kirigami.Theme.smallFont
            text: i18n("Titles and episode names come from TMDB in this language. When TMDB has no translation, the English title is used. Anime titles come from AniList. Files that are already matched get their new titles right away.")
        }

        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: i18nc("@title:group", "Naming")
        }

        Controls.ComboBox {
            Kirigami.FormData.label: i18nc("@label:listbox", "Preset:")
            model: Settings.presetNames.concat([i18nc("@item:inlistbox naming preset", "Custom")])
            currentIndex: Settings.presetIndex >= 0 ? Settings.presetIndex : Settings.presetNames.length
            onActivated: index => Settings.applyPreset(index)
        }

        PatternField {
            Kirigami.FormData.label: i18nc("@label:textbox", "Movies:")
            text: Settings.moviePattern
            exampleKind: 0
            onEdited: text => Settings.moviePattern = text
        }

        PatternField {
            Kirigami.FormData.label: i18nc("@label:textbox", "TV episodes:")
            text: Settings.episodePattern
            exampleKind: 1
            onEdited: text => Settings.episodePattern = text
        }

        PatternField {
            Kirigami.FormData.label: i18nc("@label:textbox", "Episodes without seasons:")
            text: Settings.absolutePattern
            exampleKind: 2
            onEdited: text => Settings.absolutePattern = text
        }

        Controls.Label {
            Layout.fillWidth: true
            Layout.maximumWidth: Kirigami.Units.gridUnit * 30
            wrapMode: Text.Wrap
            textFormat: Text.StyledText
            text: i18n("<b>/</b> starts a new folder. Placeholders: <b>{n}</b> title, <b>{y}</b> year, <b>{s}</b> or <b>{s00}</b> season, <b>{e}</b> or <b>{e00}</b> episode, <b>{a}</b> or <b>{a00}</b> absolute episode, <b>{t}</b> episode title.")
        }

        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: i18nc("@title:group", "Renaming")
        }

        Controls.Switch {
            Kirigami.FormData.label: i18nc("@label", "Movie folders:")
            text: i18nc("@option:check", "Give each movie its own folder")
            checked: Settings.movieFolders
            onToggled: Settings.movieFolders = checked
        }

        Controls.Label {
            Layout.fillWidth: true
            Layout.maximumWidth: Kirigami.Units.gridUnit * 30
            wrapMode: Text.Wrap
            font: Kirigami.Theme.smallFont
            text: i18n("For “Rename”. A movie lying loose among other files gets a new folder named after it. A movie that is already alone in its own folder (like “Movie.2010.1080p”) gets that folder renamed instead. Existing folders are never merged or overwritten.")
        }

        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: i18nc("@title:group", "Library Folders")
        }

        FolderField {
            Kirigami.FormData.label: i18nc("@label", "Movies:")
            folder: Settings.moviesFolder
            dialogTitle: i18nc("@title:window", "Choose Movies Folder")
            onChosen: folder => Settings.moviesFolder = folder
        }

        FolderField {
            Kirigami.FormData.label: i18nc("@label", "TV shows:")
            folder: Settings.tvFolder
            dialogTitle: i18nc("@title:window", "Choose TV Shows Folder")
            onChosen: folder => Settings.tvFolder = folder
        }

        Controls.Switch {
            Kirigami.FormData.label: i18nc("@label", "Anime:")
            text: i18nc("@option:check", "Separate folders for anime")
            checked: Settings.animeSupport
            onToggled: Settings.animeSupport = checked
        }

        FolderField {
            Kirigami.FormData.label: i18nc("@label", "Anime movies:")
            visible: Settings.animeSupport
            folder: Settings.animeMoviesFolder
            emptyText: i18nc("@info:placeholder", "Not set: uses the movies folder")
            dialogTitle: i18nc("@title:window", "Choose Anime Movies Folder")
            onChosen: folder => Settings.animeMoviesFolder = folder
        }

        FolderField {
            Kirigami.FormData.label: i18nc("@label", "Anime shows:")
            visible: Settings.animeSupport
            folder: Settings.animeShowsFolder
            emptyText: i18nc("@info:placeholder", "Not set: uses the TV shows folder")
            dialogTitle: i18nc("@title:window", "Choose Anime Shows Folder")
            onChosen: folder => Settings.animeShowsFolder = folder
        }

        Controls.Label {
            Layout.fillWidth: true
            Layout.maximumWidth: Kirigami.Units.gridUnit * 30
            wrapMode: Text.Wrap
            font: Kirigami.Theme.smallFont
            text: Settings.animeSupport
                  ? i18n("These folders are used when you choose “Rename and Move”. Kinoko treats a match as anime when TMDB lists it as animation in Japanese. Files without a folder set are only renamed.")
                  : i18n("These folders are used when you choose “Rename and Move”. Files without a folder set are only renamed.")
        }

        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: i18nc("@title:group", "The Movie Database (TMDB)")
        }

        Controls.Label {
            Kirigami.FormData.label: i18nc("@label", "Status:")
            text: Settings.tmdbKeyOverride !== ""
                  ? i18n("Using your own key")
                  : Settings.hasBuiltInTmdbKey
                    ? i18n("Using Kinoko's built-in key")
                    : i18n("This build has no key. Enter one below.")
        }

        Kirigami.PasswordField {
            Kirigami.FormData.label: i18nc("@label:textbox", "Your own key:")
            placeholderText: i18nc("@info:placeholder", "Optional")
            text: Settings.tmdbKeyOverride
            onEditingFinished: Settings.tmdbKeyOverride = text
        }

        Controls.Label {
            Layout.fillWidth: true
            Layout.maximumWidth: Kirigami.Units.gridUnit * 30
            wrapMode: Text.Wrap
            font: Kirigami.Theme.smallFont
            text: i18n("Only needed if the built-in key stops working. You can get a free key at themoviedb.org, under Settings → API. It is stored on this computer only.")
        }
    }
}
