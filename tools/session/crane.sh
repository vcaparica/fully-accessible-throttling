# crane.sh KEY KEY ...: presses keys of the crane one after another in the running session and shows what is said to each
. "$(dirname "$0")/env.sh"; n=$(wc -l < "$LOG"); s=""; for k in $*; do s="$s key $k; wait 3;"; done
bash "$S/go.sh" "${s%;}" 110 0 | grep FAIL; tail -n +$n "$LOG" | grep " say " | cut -c1-200
