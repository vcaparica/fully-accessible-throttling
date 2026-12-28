# cars.sh LOG [every]: where Ben, the orange and the green car of the derby were, step by step
awk -v n=${2:-8} '/say (event|warning|change|menu)/{sub(/^[^ ]* say /,"");print "      ##",$0;next} $2=="place"{p[$3]=$4","$5} $2=="car"{h[$3]=$5;st[$3]=$11} $2=="car"&&$3==1{if(++i%n==0)print substr($1,4,7),"me",p[1],"h"h[1],"st"st[1],"or",p[6],"gr",p[7]}' "$1"
