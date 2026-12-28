# span.py SESSION-FOLDER HH:MM:SS HH:MM:SS [step] [out.png]: the pictures between two times on one sheet; at most 24, and their times
import sys
from PIL import Image
d=sys.argv[1]; a,b=sys.argv[2:4]; k=int(sys.argv[4]) if len(sys.argv)>4 else 1; out=sys.argv[5] if len(sys.argv)>5 else 'span.png'
l=open(f'{d}/A11y/a11y.log',encoding='utf8',errors='replace').read().split('\n')
sh=[(x.split()[0],int(x.split()[2])) for x in l if ' shot ' in x and a<=x[:8]<=b][::k][:24]
s=Image.new('RGB',(4*480,((len(sh)+3)//4)*270))
for i,(t,n) in enumerate(sh): s.paste(Image.open(f'{d}/A11y/shot_{n:03}.bmp').resize((480,270)),((i%4)*480,i//4*270))
s.save(out); print(' '.join(t[3:10] for t,n in sh))
