# go.sh "step; step" [seconds] [rooms to show]: steps of tools/play_through.py in the running session; menu lines only where a list was asked for
. "$(dirname "$0")/env.sh"
PYTHONIOENCODING=utf8 timeout ${2:-112} python "$(win "$R/tools/play_through.py")" "$(win "$LOG")" -c "$1" 2>&1 | sed 's/: at once /: /' | awk '/^\[/{l=/list|carried|key/} /FAILED/{print} /^\[/||(!/ menu:/&&!/FAILED/)||(l&&/ menu:/)' | cut -c1-300
grep " film \| room " "$LOG" | tail -${3:-3} | tr '\n' ';'; echo
