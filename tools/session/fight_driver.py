# fight_driver.py LOG SECONDS OUT: rides and fights on the road from the sounds alone, 0.3 s late. Only while the game is in front.
import sys,time,ctypes,os
u=ctypes.windll.user32; k=ctypes.windll.kernel32
f=sys.argv[1]
end=time.time()+float(sys.argv[2]); began=time.time()
L,R,EN=0x25,0x27,0x0D; held=set()
def front():
    b=ctypes.create_unicode_buffer(200); u.GetClassNameW(u.GetForegroundWindow(),b,200)
    pid=ctypes.c_ulong(); u.GetWindowThreadProcessId(u.GetForegroundWindow(),ctypes.byref(pid))
    h=k.OpenProcess(0x1000,False,pid.value); n=ctypes.create_unicode_buffer(300); s=ctypes.c_ulong(300)
    k.QueryFullProcessImageNameW(h,0,n,ctypes.byref(s)); k.CloseHandle(h); return n.value.lower().endswith('throttle.exe')
def key(c,down):
    ext=1 if c in(L,R) else 0
    u.keybd_event(c,u.MapVirtualKeyW(c,0),ext|(0 if down else 2),0)
def hold(want):
    for c in list(held):
        if c not in want: key(c,False); held.discard(c)
    if front():
        for c in want:
            if c not in held: key(c,True); held.add(c)
while time.time()<end and not (os.path.exists(f) and os.path.getmtime(f)>began): time.sleep(.2)
q=[]; cue=(0,0,False,0); pos=0; hit=0; near=0
log=open(sys.argv[3],'w')
while time.time()<end:
    try:
        with open(f,encoding='utf-8',errors='replace') as h: h.seek(pos); t=h.read(); pos=h.tell()
    except OSError: t=''
    now=time.time()
    for l in t.split('\n'):
        w=l.split()
        if 'cue' in w: i=w.index('cue'); q.append((now+.3,(float(w[i+1]),float(w[i+2]),w[i+3]=='true',int(w[i+4]))))
    while q and q[0][0]<=now: cue=q.pop(0)[1]
    l,r,reach,fight=cue
    if fight:
        if reach:
            near=now; hold(set())
            if now-hit>.45 and front(): key(EN,True); time.sleep(.06); key(EN,False); hit=now; print('hit',now,file=log)
        elif now-near>1: hold({R} if int(now*3)%3==0 else set())   # look for him, on the right
        else: hold({L} if int(now*5)%2 else set())                  # was there a moment ago: too close
    else: hold({R} if l>.2 else {L} if r>.2 else set())
    time.sleep(.02)
hold(set())
