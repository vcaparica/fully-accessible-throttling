# acted.py FOLDER/SCRIPT ...: the lines, places and pauses of acted scenes, from extracted/scripts
import os,sys,re,glob; ROOT=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..')
sys.stdout.reconfigure(encoding='utf8')
for a in sys.argv[1:]:
    d,n=a.split('/'); f=[x for x in glob.glob(f'{ROOT}/extracted/scripts/{int(d):03}/*.txt') if re.search(rf'(global|local) {n}\.txt$',x)]
    for x in f:
        print('=====',a,x[-20:])
        for l in open(x,encoding='utf8',errors='replace'):
            if re.search(r'talkActor|\.msg\(|loadRoom|VIDEONAME|panCamera|setCameraAt|beginCutscene|endCutscene|delaySeconds|walkActorTo|startScript.*\(.?\d',l):
                l=re.sub(r'^\[\w+\] \([\w*]+\) *','',l.rstrip()); l=re.sub(r'sound\(0x(\w+), 0x\w+\) \+ ',r'\1 ',l); print('  '+l[:150])
