# live.sh NAME [options of ses.ps1]: one long session, to be run in the background, from the saves in W/from; next.sh NAME ends it
. "$(dirname "$0")/env.sh"; n=$1; shift; mkdir -p "$W/from"
powershell -NoProfile -ExecutionPolicy Bypass -File "$(win "$S/ses.ps1")" -N "$n" -Secs 9000 -From "$(win "$W/from")" "$@"
