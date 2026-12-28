# boxes.py ROOM ...: the areas of a room's floor on which Ben can walk
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import objects, dump_scripts, pak
with pak.open_pak(dump_scripts.GAME+"/full.data") as p: d=p.read("classic/en/ft.la1")
starts={}; l=d.index(b"LOFF")
for i in range(d[l+8]):
    r,o=struct.unpack_from("<BI",d,l+9+5*i); starts[o]=r
def walk(a,b,room,want):
    for t,x,y in dump_scripts.blocks(d,a,b):
        if t==b"ROOM": room=starts.get(x,room)
        if t==b"BOXD" and room==want:
            n=struct.unpack_from("<H",d,x+8)[0]; print("room",room,"boxes",n,"bytes",y-x)
            for i in range(n):
                v=struct.unpack_from("<8h2BH",d,x+10+i*20)
                print(i,[(v[2*k],v[2*k+1]) for k in range(4)],"mask",v[8],"flags",v[9],"scale",v[10])
        elif t in (b"LECF",b"LFLF",b"ROOM",b"RMSC"): walk(x+8,y,room,want)
for w in map(int,sys.argv[1:]): walk(0,len(d),0,w)
