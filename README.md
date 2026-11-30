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

- **Packaged releases** (once available) come with a key built in, so you don't
  need to do anything.
- **Building from source:** the key isn't part of this repository, so you need
  your own. Without one, Kinoko still runs, but it can't match files.

Getting a key is free:

1. Create an account at [themoviedb.org](https://www.themoviedb.org).
2. Go to Settings → API and request an API key.
3. Copy the "API Read Access Token" (the long one).
4. Either save it in a file called `tmdb-api-key.txt` in the project folder
   before building, or paste it into Kinoko under Settings → Your own key.

## License

GPL-3.0-or-later. See [LICENSES/GPL-3.0-or-later.txt](LICENSES/GPL-3.0-or-later.txt).

This product uses the TMDB API but is not endorsed or certified by TMDB.
The TMDB logo (`icons/tmdb-logo.svg`) belongs to TMDB and is used as described in
their [logo and attribution guidelines](https://www.themoviedb.org/about/logos-attribution).
