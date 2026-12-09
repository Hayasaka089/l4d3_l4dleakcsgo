"""Edit VMF lighting candidates only. Never launches map compilers."""
from pathlib import Path
import hashlib,json,re,shutil,time

ROOT=Path(__file__).resolve().parents[2]
BASE=ROOT/'porting/l4d2_maps'
ENTITY=re.compile(r'\bentity\s*\{[^{}]*\}')
def kv(s): return dict(re.findall(r'"([^"\n]+)"\s+"([^"\n]*)"',s))
def setkey(s,k,v):
    pattern=r'("'+re.escape(k)+r'"\s+")[^"]*(")'
    if re.search(pattern,s,re.I): return re.sub(pattern,lambda m:m[1]+str(v)+m[2],s,flags=re.I)
    return s[:-1]+'\n\t"'+k+'" "'+str(v)+'"\n}'
def light(v):
    a=list(map(float,v.split()))
    return a if len(a)==4 and min(a)>=0 else None
def fmt(a): return ' '.join(format(v,'.6g') for v in a)

def main():
    manifest=json.loads((BASE/'manifest.json').read_text(encoding='utf-8'))
    backup=BASE/'backup'/('vmf_visual_pass_'+time.strftime('%Y%m%d-%H%M%S'))
    backup.mkdir(parents=True)
    shutil.copy2(BASE/'manifest.json',backup/'manifest.json')
    report=[]
    for m in manifest:
        p=Path(m['vmf']);original=Path(m['source']).read_bytes()
        assert hashlib.sha256(original).hexdigest()==m['source_sha256'],m['name']
        src=original.decode('latin-1');text=p.read_text(encoding='latin-1')
        shutil.copy2(p,backup/p.name)
        source_env=[kv(e.group()) for e in ENTITY.finditer(src) if kv(e.group()).get('classname')=='light_environment']
        changes=[]; profiles=[]
        def edit_env(match):
            s=match.group();k=kv(s)
            if k.get('classname')!='light_environment':return s
            origin=next((e for e in source_env if e.get('id')==k.get('id')),None)
            if origin is None:raise ValueError('Original light entity not found: '+m['name'])
            sun=light(origin.get('_light',''));ambient=light(origin.get('_ambient',''))
            if sun is None:return s
            before={key:k.get(key) for key in ('_light','_ambient','SunSpreadAngle')}
            profile='low_light';scale=1.0;ambient_scale=1.12;spread=max(float(origin.get('SunSpreadAngle','0')),0.5)
            if sun[3]>=200:
                profile='daylight';scale=0.9;ambient_scale=1.2;spread=max(spread,1.0)
            elif sun[3]>=90:
                profile='dusk';ambient_scale=1.15;spread=max(spread,0.75)
            if m['name']=='c1m1_hotel':
                profile='hotel_review_candidate';scale=0.8;ambient_scale=1.6;spread=1.0
            sun[3]*=scale
            if ambient:
                ambient[3]*=ambient_scale
                # Limited fill increase for harsh daylight; no global ambient
                # floor, so sealed interiors and night/storm maps stay dark.
                if profile=='daylight':ambient[3]=max(ambient[3],min(sun[3]*0.10,float(origin.get('_light').split()[3])*0.10))
            s=setkey(s,'_light',fmt(sun))
            if ambient:s=setkey(s,'_ambient',fmt(ambient))
            s=setkey(s,'SunSpreadAngle',format(spread,'.6g'))
            # Keep real independent HDR authoring; sentinel values continue to
            # inherit the edited LDR values using this branch's native parser.
            for key,factor in [('_lightHDR',scale),('_ambientHDR',ambient_scale)]:
                authored=light(origin.get(key,'-1 -1 -1 1'))
                if authored:
                    authored[3]*=factor;s=setkey(s,key,fmt(authored))
            profiles.append(profile)
            changes.append({'id':k.get('id'),'profile':profile,'before':before,'after':{key:kv(s).get(key) for key in before}})
            return s
        text=ENTITY.sub(edit_env,text)
        envs=[kv(e.group()) for e in ENTITY.finditer(text) if kv(e.group()).get('classname')=='light_environment']
        csm_count=[0]
        def edit_csm(match):
            s=match.group();k=kv(s)
            if k.get('classname')!='env_cascade_light':return s
            csm_count[0]+=1
            active=bool(envs)
            for key,value in {'enabled':'1' if active else '0','StartDisabled':'0' if active else '1',
                              'uselightenvangles':'1','maxshadowdistance':'1200' if active else '400'}.items():s=setkey(s,key,value)
            if active:
                s=setkey(s,'angles',envs[0].get('angles','0 0 0'))
                s=setkey(s,'origin',envs[0].get('origin','0 0 0'))
            return s
        text=ENTITY.sub(edit_csm,text)
        if not csm_count[0]:
            assert not envs,'Missing cascade in sunlit map'
            ident=max(map(int,re.findall(r'"id"\s+"(\d+)"',text)))+1
            text+='\nentity\n{\n'+ '\n'.join('\t"%s" "%s"'%(k,v) for k,v in {
                'id':str(ident),'classname':'env_cascade_light','targetname':'csgo_cascade_light',
                'origin':'0 0 0','enabled':'0','StartDisabled':'1','uselightenvangles':'1','maxshadowdistance':'400'}.items())+'\n}\n'
        assert not re.search(r'"classname"\s+"shadow_?control"',text)
        # Geometry and existing lightmap repairs must be preserved verbatim.
        before_planes=re.findall(r'"plane"\s+"[^"]*"',p.read_text(encoding='latin-1'))
        assert before_planes==re.findall(r'"plane"\s+"[^"]*"',text)
        p.write_text(text,encoding='latin-1')
        m['prepared_sha256']=hashlib.sha256(p.read_bytes()).hexdigest()
        m.pop('relight',None)
        m['visual_pass']={'version':1,'profiles':profiles or ['no_sun'],'state':'uncompiled_candidate','csm':bool(envs)}
        m['status']='prepared_visual_candidate'
        report.append({'map':m['name'],'profiles':profiles or ['no_sun'],'light_changes':changes,
                       'csm_enabled':bool(envs),'csm_distance':1200 if envs else 400,
                       'geometry_preserved':True,'local_lights_fog_tonemap_and_connections_preserved':True,
                       'sha256':m['prepared_sha256']})
    (BASE/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
    (BASE/'vmf_visual_pass.json').write_text(json.dumps({'backup':str(backup),'compiled':False,'maps':report},indent=2),encoding='utf-8')
    print(json.dumps({'maps':len(report),'csm_enabled':sum(r['csm_enabled'] for r in report),'disabled_no_sun':sum(not r['csm_enabled'] for r in report),'backup':str(backup),'compiled':False}))
if __name__=='__main__':
    main()
    # Reapply the CSM/HDR compatibility contract after any aesthetic pass.
    from align_vmf_csm import main as align_csm
    align_csm()
