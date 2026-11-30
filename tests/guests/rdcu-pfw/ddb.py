"""The VxD device blocks found in a running guest's memory: init order, SDK
version, service count. The memory dump holds the guest's registry: it is
deleted as soon as it is read.
  python ddb.py PORT MEGABYTES DUMPFILE"""
import sys,struct
import os
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','rdcu-9x'))
import vm9x
P=os.path.abspath(sys.argv[3])
vm9x.qmp(int(sys.argv[1]),'pmemsave',{'val':0,'size':int(sys.argv[2])<<20,'filename':P},timeout=120)
m=open(P,'rb').read(); os.remove(P)
i=-1; seen=set()
while True:
    i=m.find(b'verP',i+1)
    if i<0: break
    b=i-0x3c
    if b<0: continue
    d=m[b:b+0x50]
    nm=d[12:20]; o=struct.unpack('<I',d[20:24])[0]; sdk,dev=struct.unpack('<HH',d[4:8])
    if nm.strip(b' \0').isalnum() and (nm,o) not in seen:
        seen.add((nm,o)); print('%08x %-8s sdk %04x dev %04x ver %d.%d svc %x reg'%(o,nm.decode(),sdk,dev,d[8],d[9],struct.unpack('<I',d[0x34:0x38])[0]))
print('by name')
for nm in (b'VMM     ',b'CONFIGMG',b'PCI     ',b'BIOS    ',b'VXDLDR  ',b'VPICD   ',b'IOS     ',b'VTD     ',b'NTKERN  '):
    j=-1
    while True:
        j=m.find(nm,j+1)
        if j<12: break
        d=m[j-12:j+60]
        if len(d)<60: break
        o=struct.unpack('<I',d[20:24])[0]; sdk,dev=struct.unpack('<HH',d[4:8])
        cp=struct.unpack('<I',d[24:28])[0]
        if cp>>28==0xC and sdk in (0x400,0x30a,0x40a): print('%08x %s sdk %04x dev %04x ver %d.%d services %x'%(o,nm.decode(),sdk,dev,d[8],d[9],struct.unpack('<I',d[52:56])[0]))
