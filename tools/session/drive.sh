# drive.sh derby|stadium|field|ending NAME SECONDS [SCENE] [KEYS] [options of ses.ps1]: a session played by one of the test players in tools
# The derby's: START=push or START=corner in the environment. What the player did is in W/NAME.txt.
. "$(dirname "$0")/env.sh"; d=$1 n=$2 s=$3; shift 3
case $d in derby) c=690;; stadium) c=797;; field) c=660 k='2:BACK,6:BACK,10:BACK';; ending) c=900;; *) echo "no test player for $d"; exit 1;; esac
[ $# -gt 0 ] && { c=$1; shift; }; [ $# -gt 0 ] && { k=$1; shift; }
timeout $((s+40)) python "$(win "$R/tools/${d}_driver.py")" "$(win "$LOG")" $((s+20)) "$(win "$W/$n.txt")" $START > "$W/$n.err" 2>&1 &
p=$!; bash "$S/run.sh" $n $s $c "$k" "$@" || kill $p 2>/dev/null; wait; tail -5 "$W/$n.err"
