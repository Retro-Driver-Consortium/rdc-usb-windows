"""Every PCI device of a regedit export of the dynamic Config Manager key
(DUMP.BAT's COM1 log) with its status and problem bytes.
  python dyn.py SERIAL.LOG"""
import re,sys
cur={};
def fl():
    k=cur.get('k','')
    if 'PCI' in k: print(k, 'status', cur.get('s'),'problem',cur.get('p'))
for l in open(sys.argv[1],errors='replace'):
    l=l.strip()
    if l.startswith('['): fl(); cur={}
    m=re.match(r'"HardWareKey"="(.*)"',l)
    if m: cur['k']=m.group(1)
    for n,c in (('Problem','p'),('Status','s')):
        m=re.match('"%s"=hex:(.*)'%n,l)
        if m: cur[c]=m.group(1)
fl()
