# Kinoko

A KDE app for renaming and organizing movies, TV shows and anime.

I made Kinoko because I wasn't happy with the free and open source options for
this, and I wanted something that feels native to KDE.

- Reads title, year, season and episode from file names
- Matches files on [TMDB](https://www.themoviedb.org), using [AniList](https://anilist.co) for anime titles
- Previews every new name before anything changes
- Naming presets for Plex, Jellyfin and Kodi
- Renames in place, or renames and moves files into your library folders
- Subtitles are renamed and moved with their video
- Never overwrites files, and every rename can be undone

## Installing

Download the file for your system from the
[latest release](https://github.com/mooncellar/kinoko/releases/latest).

Kinoko isn't on Flathub yet. I'm going to submit it, and if it's accepted I'll
update this section with a link.

### Flatpak (any distro)

1. Download `kinoko-1.1.1-x86_64.flatpak`.
2. Double-click it. Your software center (Discover, GNOME Software) opens it,
   then click **Install**. Or, in a terminal:

   ```bash
   flatpak install --user kinoko-1.1.1-x86_64.flatpak
   ```

Flatpak needs to be set up with the Flathub repository, which most distros
already have. If not, see [flathub.org/setup](https://flathub.org/setup).

To uninstall: `flatpak uninstall --user io.github.mooncellar.kinoko`

### AppImage (most distros from 2025 on)

1. Download `Kinoko-1.1.1-x86_64.AppImage`.
2. Right-click it → **Properties** → **Permissions**, tick **Is executable**
   (or run `chmod +x Kinoko-1.1.1-x86_64.AppImage`).
3. Double-click it to start Kinoko.

Optional: [Gear Lever](https://flathub.org/apps/it.mijorus.gearlever) adds
AppImages to your app menu and keeps track of them for you.

The AppImage needs a distro with glibc 2.41 or newer (for example Debian 13,
Ubuntu 25.04, Fedora 42 or newer). On older systems, use the Flatpak.

### Debian and Ubuntu (.deb)

There are two packages, pick the one for your system:

- `kinoko_1.1.1_amd64-debian-trixie.deb` for Debian 13
- `kinoko_1.1.1_amd64-ubuntu-26.04.deb` for Ubuntu 26.04

Double-click it to install it with your software center, or in a terminal:

```bash
sudo apt install ./kinoko_1.1.1_amd64-ubuntu-26.04.deb
```

Use `apt` (not `dpkg -i`), so the Qt and KDE libraries Kinoko needs are
installed too. Ubuntu 24.04 and older don't have KDE Frameworks 6, so use the
Flatpak there.

To uninstall: `sudo apt remove kinoko`

### Fedora (.rpm)

For Fedora 45:

1. Download `kinoko-1.1.1-1.fc45.x86_64.rpm`.
2. Open a terminal in the folder you downloaded it to and run:

   ```bash
   sudo dnf install ./kinoko-1.1.1-1.fc45.x86_64.rpm
   ```

Use `dnf` (not `rpm -i`), so the Qt and KDE libraries Kinoko needs are
installed too. On other Fedora versions, use the Flatpak.

To uninstall: `sudo dnf remove kinoko`

## Building

```bash
cmake -B build
cmake --build build
./build/bin/kinoko
```

Requires Qt 6, KDE Frameworks 6 (Kirigami, KI18n, KCoreAddons, KIconThemes)
and extra-cmake-modules.

### TMDB key

Kinoko looks up your files on TMDB, which needs an API key.

- **Packaged releases** come with a key built in, so you don't need to do
  anything.
- **Building from source:** the key isn't part of this repository, so you need
  your own. Without one, Kinoko still runs, but it can't match files.

Getting a key is free:

1. Create an account at [themoviedb.org](https://www.themoviedb.org).
2. Go to Settings → API and request an API key.
3. Copy the "API Read Access Token" (the long one).
4. Either save it in a file called `tmdb-api-key.txt` in the project folder
   before building, or paste it into Kinoko under Settings → Your own key.

### Building the packages

The release packages are built with the scripts in `packaging/`. The .deb, .rpm
and AppImage scripts need [Podman](https://podman.io) and build inside a
Debian, Ubuntu or Fedora container. Put your `tmdb-api-key.txt` in the project
folder first to build your key in.

```bash
packaging/deb/build-deb.sh debian:trixie
packaging/deb/build-deb.sh ubuntu:26.04
packaging/rpm/build-rpm.sh 45
packaging/appimage/build-appimage.sh
```

For the Flatpak, see the comment at the top of
`packaging/flatpak/io.github.mooncellar.kinoko.yml`.

## License

GPL-3.0-or-later. See [LICENSES/GPL-3.0-or-later.txt](LICENSES/GPL-3.0-or-later.txt).

This product uses the TMDB API but is not endorsed or certified by TMDB.
The TMDB logo (`icons/tmdb-logo.svg`) belongs to TMDB and is used as described in
their [logo and attribution guidelines](https://www.themoviedb.org/about/logos-attribution).
