# pics.py SESSION-FOLDER "regex" [out.png]: the picture taken just after each line of the log that matches, on one sheet
import os,re,sys
from PIL import Image
d,rx=sys.argv[1:3]; to=sys.argv[3] if len(sys.argv)>3 else 'pics.png'
L=open(f'{d}/A11y/a11y.log',encoding='utf-8',errors='replace').read().split('\n'); out=[]
for i,l in enumerate(L):
    if re.search(rx,l):
        for m in L[i:]:
            if ' shot ' in m:
                n=int(m.split()[2])
                if n not in out: out.append(n); print(n,l[:110])
                break
fs=[f for f in (f'{d}/A11y/shot_{n:03}.bmp' for n in out[:12]) if os.path.exists(f)]
if not fs: sys.exit('no pictures')
s=Image.new('RGB',(3*640,((len(fs)+2)//3)*360))
for i,f in enumerate(fs): s.paste(Image.open(f).resize((640,360)),((i%3)*640,i//3*360))
s.save(to)
