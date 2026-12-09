from pathlib import Path
import json,struct,zlib,re,hashlib,shutil,time,lzma
from concurrent.futures import ThreadPoolExecutor
root=Path.cwd();game=root.parent/'game';source=root/'runtime/left4dead3';p=source/'scenes/scenes.image';data=p.read_bytes();magic,version,count,strings,off=struct.unpack_from('<5I',data)
assert magic==0x46495356 and version==2 and off+16*count<=len(data)
files={zlib.crc32(str(f.relative_to(source)).replace('/','\\').lower().encode()):f for f in (source/'scenes').rglob('*.vcd')}
entries=[struct.unpack_from('<4I',data,off+16*i) for i in range(count)]
with ThreadPoolExecutor(max_workers=12) as pool:
 texts=dict(zip([e[0] for e in entries],pool.map(lambda e: files[e[0]].read_bytes(),entries)))
print('VCD source files read:',len(texts),flush=True)
output=bytearray(data);struct.pack_into('<I',output,4,3);records=[]
for i in range(count):
 crc,d,l,s=struct.unpack_from('<4I',data,off+16*i);assert d+l<=len(data) and s+8<=len(data)
 payload=data[d:d+l]
 if payload[:4]==b'LZMA':
  actual,packed=struct.unpack_from('<2I',payload,4);prop=payload[12];lc=prop%9;remainder=prop//9;lp=remainder%5;pb=remainder//5;dictionary=struct.unpack_from('<I',payload,13)[0]
  decoder=lzma.LZMADecompressor(format=lzma.FORMAT_RAW,filters=[{'id':lzma.FILTER_LZMA1,'dict_size':dictionary,'lc':lc,'lp':lp,'pb':pb}]);payload=decoder.decompress(payload[17:17+packed],max_length=actual);assert len(payload)==actual
 assert payload[:5]==b'bvcd\x04',(i,'compiled VCD version')
 text=texts[crc];assert zlib.crc32(text)==struct.unpack_from('<I',payload,5)[0],str(files[crc])
 duration,num=struct.unpack_from('<2I',data,s);assert num<32768 and s+8+4*num<=len(data)
 sounds=data[s+8:s+8+4*num];assert all(x<strings for x in struct.unpack('<'+'I'*num,sounds))
 tokens=[x for x in re.findall(r'//[^\r\n]*|"(?:\\.|[^"\\])*"|[{}]|[^\s{}"]+',text.decode('latin1')) if not x.startswith('//')]
 last=0.0;j=0
 while j<len(tokens)-3:
  if tokens[j]=='event' and tokens[j+1]=='speak' and tokens[j+3]=='{':
   depth=1;k=j+4;found=False
   while k<len(tokens) and depth:
    if tokens[k]=='{':depth+=1
    elif tokens[k]=='}':depth-=1
    elif depth==1 and tokens[k]=='time':
     start,end=float(tokens[k+1]),float(tokens[k+2]);last=end if end!=-1 else start;found=True
    k+=1
   assert found,(i,'speak without time');j=k
  else:j+=1
 speech=max(0,int(last*1000+0.5));newsummary=len(output);output.extend(struct.pack('<3I',duration,speech,num)+sounds);struct.pack_into('<I',output,off+16*i+12,newsummary)
 records.append((crc,d,l,s,newsummary))
 if (i+1)%1000==0:print("Verified scenes:",i+1,flush=True)
# Validate every payload, duration and sound list survived conversion exactly.
for crc,d,l,s,new in records:
 assert output[d:d+l]==data[d:d+l]
 duration,num=struct.unpack_from('<2I',data,s);dur2,speech,num2=struct.unpack_from('<3I',output,new)
 assert duration==dur2 and num==num2 and output[new+12:new+12+4*num]==data[s+8:s+8+4*num]
backup=root/'porting/deployment_backup'/time.strftime('%Y%m%d-%H%M%S-scene-image');backup.mkdir(parents=True)
for label,dest in [('runtime',p),('game',game/'left4dead3/scenes/scenes.image')]:
 shutil.copy2(dest,backup/(label+'-scenes-v2.image'));dest.write_bytes(output)
report={'format_before':2,'format_after':3,'scenes':count,'strings':strings,'source_crc_verified':count,'compiled_payloads_preserved':count,'sound_lists_preserved':count,'last_speech_source':'CRC-matched authored VCD, final SPEAK event end/start as CChoreoScene::FindLastSpeakTime','sha256_before':hashlib.sha256(data).hexdigest(),'sha256_after':hashlib.sha256(output).hexdigest(),'backup':str(backup)}
(root/'porting/scene_image_conversion.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report))
