#!/bin/sh
set -eu
test -x /app/libexec/io.github.bottle_apps.TwitchVODownloader
test -x /app/bin/TwitchDownloaderCLI
sha256sum -c /app/libexec/twitchdownloader/cli.sha256
deps=$(LD_TRACE_LOADED_OBJECTS=1 /app/libexec/io.github.bottle_apps.TwitchVODownloader)
case "$deps" in *"not found"*) echo "$deps" >&2; exit 1 ;; esac
case "$deps" in *libgtk-3.so*) ;; *) echo "GTK 3 library missing" >&2; exit 1 ;; esac
grep -aq gtk_file_chooser_native_new /app/libexec/io.github.bottle_apps.TwitchVODownloader
grep -aq gtk_native_dialog_run /app/libexec/io.github.bottle_apps.TwitchVODownloader
self_out=$(/app/bin/twitchvodownloader --self-test)
printf '%s\n' "$self_out"
case "$self_out" in
  *"TwitchVODownloader clip handling OK"*) ;;
  *) echo "Clip handling self-test missing" >&2; exit 1 ;;
esac
command -v ffmpeg
ffmpeg -version >/dev/null
# The upstream parser can return 1 for help and version.
rc=0
result=$(/app/bin/TwitchDownloaderCLI --help 2>&1) || rc=$?
if [ "$rc" -gt 1 ]; then printf '%s\n' "$result" >&2; exit "$rc"; fi
for item in info videodownload clipdownload chatdownload chatrender; do
  case "$result" in
    *"$item"*) ;;
    *) printf 'CLI help missing %s\n%s\n' "$item" "$result" >&2; exit 1 ;;
  esac
done
if ffmpeg -hide_banner -encoders 2>/dev/null | grep -qw libx264; then
  echo 'libx264 available'
else
  echo 'WARNING libx264 unavailable. Check chat rendering separately.' >&2
fi
echo 'CLI and FFmpeg OK'
