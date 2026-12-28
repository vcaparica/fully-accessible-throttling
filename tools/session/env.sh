# Read by the other scripts here. R: the project. W: the work folder, with the copy of the game in W/game; FT_WORK sets another one.
R=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd); W=${FT_WORK:-$R/sessions/work}
S=$R/tools/session; LOG=$W/game/A11y/a11y.log; mkdir -p "$W"
win(){ cygpath -m "$1"; }
