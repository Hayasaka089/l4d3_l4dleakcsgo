"""Cross-check textual Director getter inventory against decoded ELF rel32 calls.

An immediate stack write is a candidate argument, not proof of reaching
definition: preserve the decoded window for manual control-flow verification.
"""
import argparse
import bisect
import collections
import json
from pathlib import Path
import re
import struct
import subprocess

ROOT = Path(__file__).resolve().parents[2]
BASE = Path('C:/ReverseEngineering/L4D2/Server')
GETTERS = {0x86a5c0: 'int', 0x868c20: 'float', 0x86d8a0: 'string', 0x86d710: 'vector'}
OFFSET = 0x10000

def main():
    p = argparse.ArgumentParser()
    p.add_argument('--binary', type=Path, default=BASE/'Binary/server.so')
    p.add_argument('--export', type=Path, default=BASE/'Exports/server.so_ALL_decompiled.cpp')
    p.add_argument('--objdump', default='C:/Program Files/LLVM/bin/llvm-objdump.exe')
    p.add_argument('--out', type=Path, default=ROOT/'porting/logs/native_director_getter_machine_calls.json')
    args = p.parse_args()
    data = args.binary.read_bytes()
    assert data[:6] == b'\x7fELF\x01\x01'
    phoff = struct.unpack_from('<I', data, 28)[0]
    entsize, count = struct.unpack_from('<HH', data, 42)
    segments = [struct.unpack_from('<8I', data, phoff+i*entsize) for i in range(count)]
    def cstring(addr):
        for typ, off, va, _, size, _, flags, _ in segments:
            if typ == 1 and va <= addr < va+size:
                start = off+addr-va
                end = data.find(b'\0', start, min(start+160, off+size))
                if end >= 0:
                    value = data[start:end]
                    if re.fullmatch(rb'[A-Za-z_][A-Za-z_0-9]*', value):
                        return value.decode('ascii')
        return None
    owners = [int(m,16)-OFFSET for m in re.findall(r'//===== FUN_([0-9a-fA-F]{8}) @',args.export.read_text(encoding='latin1'))]
    groups = collections.defaultdict(list)
    for typ, off, va, _, size, _, flags, _ in segments:
        if typ != 1 or not flags & 1:
            continue
        seg = data[off:off+size]
        for m in re.finditer(b'\xe8',seg):
            i=m.start()
            if i+5 > len(seg):
                continue
            site=va+i
            dest=site+5+struct.unpack_from('<i',seg,i+1)[0]
            if dest in GETTERS:
                idx=bisect.bisect_right(owners,site)-1
                groups[idx].append((site,dest))
    rows=[]
    for idx, candidates in sorted(groups.items()):
        start=owners[idx]
        stop=owners[idx+1] if idx+1<len(owners) else max(x for x,_ in candidates)+5
        dis=subprocess.check_output([args.objdump,'-d',f'--start-address={start:#x}',f'--stop-address={stop:#x}',str(args.binary)],text=True)
        lines=[line.strip() for line in dis.splitlines() if re.match(r'\s*[0-9a-f]+:',line)]
        locations={int(line.split(':',1)[0],16):i for i,line in enumerate(lines)}
        for site,dest in candidates:
            i=locations.get(site)
            verified=i is not None and bool(re.search(r'\bcalll\s+0x'+f'{dest:x}'+r'\b',lines[i]))
            window=lines[max(0,i-14):i+4] if verified else []
            key=None
            slot=8 if GETTERS[dest]=='vector' else 4
            if verified:
                for line in reversed(window[:min(14,i)]):
                    m=re.search(r'\bmovl\s+\$(\d+),\s*'+str(slot)+r'\(%esp\)',line)
                    if m:
                        key=cstring(int(m[1])); break
                    if re.search(r',\s*'+str(slot)+r'\(%esp\)',line):
                        break
            rows.append(dict(owner_hint=f'{start+OFFSET:08x}',site=f'{site:08x}',getter=f'{dest+OFFSET:08x}',type=GETTERS[dest],decoded_call=verified,immediate_key_candidate=key,window=window))
    prior=json.loads((ROOT/'porting/logs/native_director_script_calls_final.json').read_text(encoding='utf8'))
    old=collections.Counter((r['owner'],r['getter']) for r in prior['rows'])
    actual=collections.Counter((r['owner_hint'],r['getter']) for r in rows if r['decoded_call'])
    report=dict(candidate_count=len(rows),decoded_count=sum(r['decoded_call'] for r in rows),textual_count=prior['calls'],groups_with_more_decoded_calls=[dict(owner=k[0],getter=k[1],decoded=n,textual=old[k]) for k,n in actual.items() if n>old[k]],rows=rows,caveat='Owner hints use preceding export marker, not recovered function boundaries. Immediate candidates require argument dataflow review; indirect/tail calls not enumerated.')
    args.out.write_text(json.dumps(report,indent=2)+'\n',encoding='utf8')
    print({k:v for k,v in report.items() if k not in ('rows','groups_with_more_decoded_calls')})

if __name__=='__main__':
    main()
