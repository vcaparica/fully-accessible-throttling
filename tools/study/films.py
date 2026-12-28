# films.py OUT-FOLDER NAME ...: takes films out of the game and puts twenty pictures of each on a sheet. Needs ffmpeg.
import sys,subprocess,os,glob,concurrent.futures as cf
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..')); import pak,dump_scripts as ds
from PIL import Image,ImageDraw
out=sys.argv[1]; names=sys.argv[2:]
with pak.open_pak(ds.GAME+"/full.data") as p:
    all={x.lower().replace('\\','/'):x for x in (p.namelist() if hasattr(p,'namelist') else p.names())}
    for n in names:
        k=f'videohd/{n}.ogv'
        if k not in all: print('missing',n,[x for x in all if n[:5] in x]); continue
        if not os.path.exists(f'{out}/{n}.ogv'): open(f'{out}/{n}.ogv','wb').write(p.read(all[k]))
def one(n):
    f=f'{out}/{n}.ogv'
    if not os.path.exists(f): return
    d=float(subprocess.run(['ffprobe','-v','error','-show_entries','format=duration','-of','csv=p=0',f],capture_output=True,text=True).stdout or 0)
    step=max(.4,d/20); 
    for x in glob.glob(f'{out}/{n}_*.png'): os.remove(x)
    subprocess.run(['ffmpeg','-v','error','-threads','1','-y','-i',f,'-vf',f'fps=1/{step},scale=400:-1',f'{out}/{n}_%03d.png'])
    fs=sorted(glob.glob(f'{out}/{n}_*.png')); 
    if not fs: return n,d,0
    w,h=Image.open(fs[0]).size; s=Image.new('RGB',(5*w,(len(fs)+4)//5*h))
    for i,x in enumerate(fs):
        im=Image.open(x).convert('RGB'); ImageDraw.Draw(im).text((4,4),f'{(i+.5)*step:.1f}',fill='yellow',font_size=22); s.paste(im,(i%5*w,i//5*h)); os.remove(x)
    s.save(f'{out}/{n}.png'); return n,round(d,1),round(step,2)
with cf.ThreadPoolExecutor(3) as e: print(*[r for r in e.map(one,names) if r],sep='\n')
