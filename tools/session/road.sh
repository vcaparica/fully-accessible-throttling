# road.sh LOG [lines]: the road's own events
grep -aEv "shot|key table| keys |foe rest|ben rest|hotspots|^ |message|menu 9|main menu|panel|carried|people|control|actor|verbs|choices|raw input" "$1" | awk '/ room 13/{p=1}p' | cut -c4-190 | head -${2:-120}
