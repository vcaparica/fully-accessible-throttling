# dasm.py ADDRESS LENGTH (both hexadecimal): the program's code there    dasm.py x VALUE ...: where in the code a number stands
# Addresses are before relocation, as in src/game/addresses.h. Needs capstone and pefile.
import os,sys; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..')); import dump_scripts
import sys,pefile,capstone,re
pe=pefile.PE(os.path.join(dump_scripts.GAME,'Throttle.exe'),fast_load=True); base=pe.OPTIONAL_HEADER.ImageBase
d=pe.get_memory_mapped_image()
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
def dis(a,n):
    for i in md.disasm(d[a-base:a-base+n],a): print(f"{i.address:x} {i.mnemonic} {i.op_str}")
if sys.argv[1]=='x':
    for v in sys.argv[2:]:
        b=int(v,16).to_bytes(4,'little')
        t=pe.sections[0]; lo=t.VirtualAddress; code=d[lo:lo+t.Misc_VirtualSize]
        print(v,[hex(base+lo+m.start()) for m in re.finditer(re.escape(b),code)][:40])
else: dis(int(sys.argv[1],16),int(sys.argv[2],16))
