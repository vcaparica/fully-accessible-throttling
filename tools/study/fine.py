# fine.py OUT.png FILMS-FOLDER NAME:FROM:TO:STEP ...: a stretch of a film, in seconds, picture by picture; films.py first
import sys,subprocess,os,glob
from PIL import Image,ImageDraw
out=sys.argv[1]; rows=[]
for a in sys.argv[3:]:
    n,f,t,s=a.split(':'); f,t,s=map(float,(f,t,s)); src=f'{sys.argv[2]}/{n}.ogv'
    for x in glob.glob(sys.argv[2]+'/fine_*.png'): os.remove(x)
    subprocess.run(['ffmpeg','-v','error','-ss',str(f),'-t',str(t-f),'-i',src,'-vf',f"fps=1/{s},scale=375:-2",sys.argv[2]+'/fine_%03d.png'],check=False)
    ims=[Image.open(x).convert('RGB') for x in sorted(glob.glob(sys.argv[2]+'/fine_*.png'))]
    for k,i in enumerate(ims): ImageDraw.Draw(i).text((4,2),f'{n} {f+k*s:.1f}',fill='yellow',font_size=17)
    for k in range(0,len(ims),5): rows.append(ims[k:k+5])
h=max(i.height for r in rows for i in r); s=Image.new('RGB',(1875,h*len(rows)))
for y,r in enumerate(rows):
    for x,i in enumerate(r): s.paste(i,(x*375,y*h))
s.save(out,quality=85); print(out,s.size)
