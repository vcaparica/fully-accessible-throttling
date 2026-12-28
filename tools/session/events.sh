# events.sh LOG [lines] [regex]: what matters of a session's log. road.sh and cars.sh show the road's and the derby's own lines.
awk '/ room [1-9]/{p=1} p' "$1" | grep -avE "shot|key table| keys |menu [0-9]|^    0|main menu|panel|verbs|shown|^    HOT|mouse |choices|actor (5|8) |costume" | grep -aE "${3:-.}" | cut -c1-210 | head -${2:-120}
