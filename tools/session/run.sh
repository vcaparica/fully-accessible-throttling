# run.sh NAME SECONDS SCENE KEYS [options of ses.ps1]: a short session, up to three tries; its log in W/NAME.log, the folder's name in W/NAME.dir
. "$(dirname "$0")/env.sh"; n=$1 s=$2 c=$3 k=$4; shift 4
for i in 1 2 3; do
  m=$n-$(date +%H%M%S)
  powershell -NoProfile -ExecutionPolicy Bypass -File "$(win "$S/ses.ps1")" -N $m -Secs $s -Scene $c -Keys "$k" "$@" > "$W/$n.out" 2>&1 </dev/null
  echo "$n try $i $(date +%T): $(grep -v 'yes$' "$W/$n.out" | head -3 | tr '\n' ' ')"
  if grep -q "scene started" "$W/$n.out" || [ "$c" = 0 ]; then cp "$W/$m/A11y/a11y.log" "$W/$n.log" && echo $m > "$W/$n.dir"; exit; fi
  grep -q "no copy of the game" "$W/$n.out" && exit 1
  sleep 46
done
exit 1
