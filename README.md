# TwitchVODownloader

TwitchVODownloader is an unofficial Flatpak for Linux x86_64. It packages the [mohad12211 Linux GUI](https://github.com/mohad12211/twitch-downloader-gui/tree/fc9b214ad359d13352766c2c877a97e496903a1c) with [TwitchDownloaderCLI 1.56.7 by lay295](https://github.com/lay295/TwitchDownloader/releases/tag/1.56.7). Release 1.56.7-3 uses CLI 1.56.7 with packaging revision 3. This test recipe is intended for [bottle-apps/TwitchVODownloader](https://github.com/bottle-apps/TwitchVODownloader).

## Build

Install the Freedesktop 26.08 SDK and Platform for your user. Run the following in a clean checkout with Flatpak Builder.

```sh
flatpak-builder --user --repo=repo build io.github.bottle_apps.TwitchVODownloader.yml
```

The GUI is pinned to master commit fc9b214ad359d13352766c2c877a97e496903a1c, which supports VOD quality selection. The matching [libui fork](https://github.com/mohad12211/libui-ng/tree/e982ce14f8b04b50274ef24e214066efda19395b) is built from source after checking the header. The CLI module pins the official Linux x64 ZIP and three notices by SHA256. The executable is self-contained and must not be stripped. No host .NET SDK is required. The recipe runs offline quality and temporary storage tests before export.

## Integration

- This is an in-place update for TwitchVODownloader. The original Twitch Downloader installation remains independent.
- Native GTK 3 dialogs use the desktop FileChooser portal where available. Downloads is the only requested user folder. Individual files and folders can be granted through the portal.
- The GUI resolves the default temporary path with GLib under XDG_CACHE_HOME/twitchvodownloader/tmp on each launch. The previous /tmp default migrates once. Other custom locations are retained. The Use default button restores automatic mode. A write probe uses a unique file and removes it immediately.
- The GUI uses the bundled CLI by default. Keep the custom binary option disabled. Parsed arguments are passed to an executable without a shell.
- The upstream quality picker reads stream dimensions and frame rates from the bundled CLI's info output. An asynchronous lookup has a 20 second timeout. The UI discards stale results, sorts and deduplicates entries and passes the selected quality to the CLI using -q. With no available list, Best (automatic) remains available. The list uses public metadata. A requested variant may be replaced by the best stream if it becomes unavailable.
- The Clip Downloader validates JSON responses, stores an arbitrary number of clip quality names dynamically (including 120 FPS variants such as 1080p120), formats clip durations dynamically without fixed-width buffer overflows, safely quotes CLI arguments, and tolerates failed or corrupt thumbnail decoding without terminating.
- The VOD command uses the Rename collision policy. The sandbox requests network, Wayland with fallback X11, IPC and the Downloads directory. It does not request full home access.
- The CLI and GUI have separate licenses and authors. See the upstream repositories, notices in /app/libexec/twitchdownloader and /app/share/licenses/io.github.bottle_apps.TwitchVODownloader. Preserve the exact source revisions and patches with any distribution. The code in vod-quality.c and vod-quality.h is licensed under GPL-3.0-or-later.

## Test after installing

```sh
app=io.github.bottle_apps.TwitchVODownloader
flatpak run --user "$app" --self-test
flatpak run --user --command=/app/libexec/bottle-test-runtime "$app"
flatpak run --user "$app"
```

Use Get info on a public recording you have permission to save. Pick an available quality and download a 30 second sample. Confirm the decoded resolution in your player and repeat with another quality. Test a second recording and check that its list replaces the first. Test Save As both inside and outside Downloads with fresh file names. Verify the system folder chooser, cancellation, custom folder persistence and Use default. The offline self-test exercises the default directory and migration in memory. It does not open a real portal or contact Twitch.
