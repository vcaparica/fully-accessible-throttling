# silent.py LOG [least s]: stretches of a session without speech while Ben cannot be moved, with the event each can hang on
import sys,os,re,glob,collections
ROOT=os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace('\\','/'); sys.path.insert(0,ROOT+'/tools'); sys.stdout.reconfigure(encoding='utf8')
import pak,dump_scripts
def table(lang):
    with pak.open_pak(dump_scripts.GAME+"/full.data") as p: d=p.read(f'localization/{lang}.speech.info')
    s=d.split(b'\0'); return {s[i]:s[i+1].decode('cp1252') for i in range(len(s)-1) if re.fullmatch(rb'[\w .\-]*LINE ?\d+\w*',s[i])}
norm=lambda t: re.sub(r'\W+','',t).lower()
pt,en=table('pt'),table('en')
hexes=collections.defaultdict(list)
for f in glob.glob(ROOT+'/extracted/scripts/*/*.txt'):
    t=open(f,encoding='utf8',errors='replace').read()
    for h,l in re.findall(r'sound\(0x(\w+), 0x\w+\) \+ ((?:"[^"]*"| \+ |wait\(\))+)',t): hexes[norm(l.replace('wait()',''))].append((h,f.replace('\\','/').split('/')[-2]+'/'+f.replace('\\','/').split('/')[-1][:-4]))
def voice(line):
    r=[]
    for k,v in pt.items():
        if norm(v)==norm(line): r+=hexes.get(norm(en.get(k,'?')),[])
    return sorted(set(r))
if __name__=='__main__':
    least=float(sys.argv[2]) if len(sys.argv)>2 else 5
    sec=lambda t:int(t[:2])*3600+int(t[3:5])*60+float(t[6:12])
    last=None; free=False; events=[]
    for l in open(sys.argv[1],encoding='utf8',errors='replace'):
        m=re.match(r'(\d\d:\d\d:\d\d\.\d+) (\w+) (.*)',l)
        if not m: continue
        t,k,r=m.groups(); T=sec(t)
        if k=='say':
            kind=r.split()[0]
            if last and not free and T-last[0]-len(last[2])*.065>=least:
                print(f'{last[1]} {T-last[0]:.0f}s after "{last[2][:60]}" {voice(last[2])[:2]}'); [print('      ',e) for e in events]
            free=kind in('menu','place'); last=(T,t[:8],r.split(' ',1)[1].replace('at once ','') if ' ' in r else ''); events=[]
        elif k in('room','film') or (k=='ride' and 'part' in r) : events.append(f'{t[:8]} +{T-last[0]:.1f} {k} {r}' if last else t)
