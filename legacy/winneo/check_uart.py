"""Extract the last WinNeo diagnostic run only. Do not forward raw serial logs."""
import re, sys
from pathlib import Path
lines=[]
for line in Path(sys.argv[1]).read_text(errors='replace').splitlines():
    match=re.search(r'WN1[0-5] .*',line)
    if not match: continue
    row=match.group()
    if row.startswith('WN10 ') or (lines and lines[-1].startswith('WN15 ')): lines=[]
    lines.append(row)
for row in lines: print(row)
if not lines or not lines[-1].startswith('WN15 stop=0 '):
    raise SystemExit('Incomplete capture or diagnostic stop')
if [s[:4] for s in lines]!=['WN%d'%i for i in range(10,16)]:
    raise SystemExit('Missing or duplicate stage')
def number(i,key,base=16):
    m=re.search(r'\b'+key+r'=([a-fA-F0-9]+)\b',lines[i])
    if not m:raise SystemExit('Missing '+key)
    return int(m[1],base)
ram=number(1,'RAM')
size=number(1,'bytes')
n=number(3,'CAP0')&65535
m=number(3,'MAXNUMIRQ')&65535
if not (number(0,'base')==0x301000000 and number(0,'size')==0x1cc000
        and 1<<40<=ram<ram+size<=(1<<40)+(8<<30)
        and number(2,'CNTFRQ',10)==24000000 and number(2,'EL',10)==2
        and 0<number(2,'delta',10)<24000000 and 1092<n<=m<=4096 and m%32==0
        and number(4,'lines',10)==n and number(4,'max',10)==m
        and number(4,'mask_set')==65536+4*m+m//4
        and number(4,'mask_clear')==65536+4*m+3*m//8):
    raise SystemExit('Inconsistent J700 measurements')
print('Consistent diagnostic records only. IRQ delivery and Windows boot untested.')
