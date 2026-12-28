# save.sh SLOT [over]: saves the running test game; over: the slot is taken, say yes to the question (game in Portuguese)
. "$(dirname "$0")/env.sh"; yes=""; [ "$2" = over ] && yes="key LEFT; wait .5; key ENTER; wait 1; "
bash "$S/go.sh" "free; key ESC; wait 2; menu Salvar; menu $1,; ${yes}wait 2; key ESC; wait 2; menu Retomar; wait 1" 45 1
