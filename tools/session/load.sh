# load.sh SLOT: loads a save from the main menu once the game is up (game in Portuguese)
. "$(dirname "$0")/env.sh"; until grep -q "say menu" "$LOG" 2>/dev/null; do sleep .5; done; sleep 5
bash "$S/go.sh" "menu Carregar; menu $1,; quiet 3; free; key F1; wait 1.5"
