# seq.py LOG HH:MM:SS HH:MM:SS: the lines with their voice numbers, and the rooms and films. The credits' lines are not shown
import sys,re,silent
for l in open(sys.argv[1],encoding='utf8',errors='replace'):
    if sys.argv[2]<=l[:8]<=sys.argv[3]:
        w=l.split(' ',3)
        if w[1]=='say' and w[2] in('dialogue','scene','place'): v=silent.voice(l.split(' ',3)[3].strip()); print(l[3:11],w[2][:5],'/'.join(x[0]+' '+x[1] for x in v[:2]),w[3].strip()[:70])
        elif w[1] in('room','film'): print(l[3:11],'   ***',w[1],w[2].strip())
