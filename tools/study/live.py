# live.py ADDRESS LENGTH (both hexadecimal; address before relocation): reads the running game's memory. Imported: rd(address, length)
import ctypes as c,re,subprocess,sys
from ctypes import wintypes as w
k=c.windll.kernel32; k.OpenProcess.restype=c.c_void_p
m=re.search(r'hrottle.exe\s+(\d+)',subprocess.run('tasklist',capture_output=True,text=True,errors='replace').stdout) or sys.exit('the game is not running')
pid=int(m[1])
h=c.c_void_p(k.OpenProcess(0x410,False,pid))
mods=(c.c_void_p*200)(); n=w.DWORD(); c.windll.psapi.EnumProcessModulesEx(h,mods,c.sizeof(mods),c.byref(n),3); D=mods[0]-0x400000
def rd(a,s,raw=False):
    b=(c.c_ubyte*s)(); r=c.c_size_t(); k.ReadProcessMemory(h,c.c_void_p(a if raw else a+D),b,s,c.byref(r)); return bytes(b[:r.value])
if __name__=='__main__':
    a,n=int(sys.argv[1],16),int(sys.argv[2],16); d=rd(a,n)
    for i in range(0,len(d),16): print(f'{a+i:x}',d[i:i+16].hex(' ',4),''.join(chr(x) if 32<=x<127 else '.' for x in d[i:i+16]))
