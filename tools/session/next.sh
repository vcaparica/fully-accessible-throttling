# next.sh NAME: ends the session NAME, waits until all is put back, and keeps its saves in W/from for the next one; those before go to W/from.before
. "$(dirname "$0")/env.sh"; cd "$W" || exit 1; [ -n "$1" ] && [ -d "$1" ] || { echo "no session called '$1'"; exit 1; }
touch "$1/stop.txt"; while tasklist | grep -qi throttle.exe || [ -e game/A11y ]; do sleep .5; done; sleep 1
[ -d "$1/savedata_new" ] || { echo "the session made no saves"; exit 0; }
rm -rf from.before; [ -d from ] && mv from from.before; mkdir from
for f in $(ls "$1/savedata_new" | sort); do cp "$1/savedata_new/$f" "from/${f#*_}"; done; ls from
