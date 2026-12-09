import csv,hashlib,json,pathlib,subprocess,os,re,collections,datetime,sys,shutil
root=pathlib.Path.cwd()
cs=pathlib.Path(r'C:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\cstrike15_src-master')
l4=pathlib.Path(r'C:\Users\GUSTAVO POLONIO\Downloads\l4d2')
roots={'CSGO':cs,'L4D2':l4,'TERROR':root}
for r in roots.values():
    assert (r/'game/client').is_dir() and (r/'game/server').is_dir() and (r/'game/shared').is_dir(),r
out=root/'porting'
exts={'.cpp','.c','.h','.hpp','.inl','.inc','.vpc','.vcxproj','.proto','.fxc','.vsh','.psh','.hlsl','.res','.nut','.nuc','.txt'}
def digest(p):
    h=hashlib.sha256()
    with p.open('rb') as f:
        for b in iter(lambda:f.read(1048576),b''):h.update(b)
    return h.hexdigest()
def collect(r):
    d={}
    for section in ('game/client','game/server','game/shared'):
        for base,dirs,files in os.walk(r/section):
            dirs[:]=[x for x in dirs if not x.lower().startswith(('build','debug','release','generated_proto','.')) and x.lower() not in ('x64','win32','obj','ipch')]
            for f in files:
                p=pathlib.Path(base)/f
                if p.suffix.lower() not in exts:continue
                rel=p.relative_to(r).as_posix()
                d[rel.lower()]=(rel,digest(p),p.stat().st_size)
    return d
tables={k:collect(r) for k,r in roots.items()}
for k,d in tables.items():print(k,len(d),flush=True)
idx={k:collections.defaultdict(list) for k in roots}
for k,d in tables.items():
    for rel,h,size in d.values():idx[k][h].append(rel)
# registration from actual project XML (not proof of successful compilation).
import xml.etree.ElementTree as ET
reg=collections.defaultdict(list)
for f in (root/'game/client/client_terror.vcxproj',root/'game/server/server_terror.vcxproj'):
    for e in ET.parse(f).iter():
        if e.tag.split('}')[-1] not in ('ClCompile','ClInclude'):continue
        v=e.get('Include','')
        if not v or '$' in v:continue
        try: rel=(f.parent/v).resolve().relative_to(root).as_posix().lower()
        except ValueError:continue
        reg[rel].append(f.name+':'+e.tag.split('}')[-1])
with (out/'CSGO_L4D2_archivos_20261206.csv').open('x',encoding='utf-8-sig',newline='') as f:
    w=csv.writer(f);w.writerow(['ruta_logica','CSGO_ruta','CSGO_sha256','L4D2_ruta','L4D2_sha256','TERROR_ruta','TERROR_sha256','estado_archivo','TERROR_rutas_hash_identico','registro_vcxproj'])
    for key in sorted(set().union(*[set(t) for t in tables.values()])):
        c,l,t=[tables[k].get(key) for k in roots]
        same=set()
        for x in (c,l):
            if x:same.update(idx['TERROR'].get(x[1],[]))
        if t and any(x and x[1]==t[1] for x in (c,l)):state='identico a referencia'
        elif t and (c or l):state='ruta presente; contenido diferente'
        elif t:state='solo rama activa'
        elif same:state='ruta ausente; candidato identico por SHA256'
        else:state='ruta ausente; equivalencia funcional no evaluada'
        w.writerow([key,c[0] if c else '',c[1] if c else '',l[0] if l else '',l[1] if l else '',t[0] if t else '',t[1] if t else '',state,'; '.join(sorted(same)), '; '.join(reg.get(key,[]))])
# Exact token searches, including dependency directories. Evidence is not an ABI or runtime test.
spec=[
('P0','Cliente: fábrica VClient018',r'\bVClient018\b|\bCLIENT_DLL_INTERFACE_VERSION\b','engine; public/cdll_int.h; game/client/cdll_client_int.cpp','Verificar puntero CreateInterface y Connect/Init con DLL x64','prueba de fabrica; arranque'),
('P0','GameUI011',r'\bGameUI011\b|EXPOSE_SINGLE_INTERFACE_GLOBALVAR\s*\(\s*CGameUI\s*,\s*IGameUI','common/GameUI; engine; game/client/terror/gameui','Compilar implementacion restaurada; comprobar registro e Init','factory; menu visible'),
('P0','GameConsole004',r'\bGameConsole004\b|EXPOSE_SINGLE_INTERFACE_GLOBALVAR\s*\(\s*CGameConsole\s*,\s*IGameConsole','common/GameUI; VGUI; game/client/terror/gameui','Comprobar ABI Shutdown y panel de consola','factory; toggleconsole; comando'),
('P0','ServerGameDLL005 / inicialización',r'\bServerGameDLL005\b|\bINTERFACEVERSION_SERVERGAMEDLL\b','public/eiface.h; engine; game/server','Comprobar DLL Release coordinada','factory; GameDLLInit; mapa'),
('P0','Matchmaking IMatchExtL4D',r'\bIMatchExtL4D\b','matchmaking; public; GameUI','Comprobar proveedor y consumidor real','crear sala; buscar; unir; iniciar'),
('P0','Matchmaking IMatchNetworkMsgController',r'\bIMatchNetworkMsgController\b','matchmaking; public; engine','Comprobar version y tabla virtual','factory; sesiones Steam'),
('P1','Tablas de red por eje',r'\bCNetworkVectorXY(?:Z)?\b|SendPropFloat\s*\(\s*SENDINFO\s*\(\s*m_vecVelocity\[','public/networkvar.h; client/server; engine','Comparar send/recv y notificaciones por componente','spawn; delta; map change'),
('P1','Predicción y movimiento',r'\bCPrediction::RunCommand\b|\bCGameMovement::ProcessMovement\b|\bIPrediction\b','game/client; game/shared; engine','Comparar slots, correccion y replay','movimiento local y latencia'),
('P1','User messages protobuf/legacy',r'\bTERROR_UM_LEGACY\b|\bCTerrorLegacyUserMessage\b|\bDispatchUserMessage\b','common proto; game/client; game/server','Verificar envelope, payload y dispatch','mensajes HUD; mensajes fiables'),
('P1','Transición / changelevel',r'\bCChangeLevel\b|\bHost_Changelevel\b|\bLevelInitPostEntity\b','engine; client/server; game/shared','Comparar lifecycle, save/restore y estado persistente','c1m1 a c1m2; volver menu'),
('P1','NextBot / Director',r'\bINextBot\b|\bCDirector\b|\bNextBotManager\b','game/server; game/shared; nav; vscript','Comparar hooks y scheduler','infectados y bots; campaña'),
('P1','VScript / NetProps',r'\bIScriptVM\b|\bCNetPropManager\b|\bNetProps\b','vscript; public; game/server; game/shared','Comparar interfaz VM, callbacks y netprops','script real; mutation'),
('P2','CSM cascaded shadow maps',r'\bcsm_parallel_split\b|\bDT_CascadeLight\b|\bC_EnvCascadeLight\b|\bCEnvCascadeLight\b','engine; game; materialsystem; shader','Revisar registro, condiciones y ruta draw','BSP compatible CSM on/off; BSP original'),
('P2','FXAA',r'\bFXAA\b|\bmat_fxaa\b|\bfxaa_[a-z0-9_]+\b','materialsystem; client view; engine','Revisar shader y pass de postproceso','capturas on/off'),
('P2','Decals con normales',r'\bDecalModulate\b|\bDecalLightmappedGeneric\b|\bdecal_bumpmap\b|\bdecalnormal\b','materialsystem; engine decals; shader','Comprobar normal/bump y permutaciones','impactos con luz rasante'),
('P2','Iluminación props',r'\bComputeStaticPropLighting\b|\bStaticPropLighting\b|\bSTATIC_PROP_LIGHTING\b|\bstaticproplighting\b','engine; studiorender; vrad; public','Comparar iluminación horneada y dinámica','props en BSP original'),
('P2','Iluminación viewmodel',r'\bGetViewModelLightingOrigin\b|\bViewModelLighting\b|\bviewmodel_lighting\b','game/client; studiorender; engine','Comparar origen y render flags','arma en zonas luz/sombra'),
('P2','Streaming de texturas',r'\bTextureStreaming\b|\bTextureStream\b|\bmat_texturestreaming\b|\bTEXTUREFLAGS_STREAMABLE\b|\bStreamableTexture\b','materialsystem; engine; filesystem; vtf','Identificar uploader/cache y ConVars','residencia mip; cambio mapa'),
('P2','Shaders de mezcla',r'\bWorldVertexTransition\b|\bLightmapped_4WayBlend\b|\bLightmappedGeneric\b|\bblendmodulatetexture\b','materialsystem/stdshaders; tools','Comparar parámetros y permisos de shader','mapas materiales de mezcla'),
('P2','Escalado props',r'\bprop_static.*scale\b|\bSetModelScale\b|\bSTATIC_PROP_SCALE\b|\bm_flUniformScale\b','game/server; engine; vbsp; public','Comparar visual y colision por tipo prop','escala y colisión'),
('P2','Combinación props',r'\bStaticPropCombine\b|\bCombineStaticProps\b|\bpropcombine\b|\bstaticpropcombine\b','utils/vbsp; studiorender; engine','Identificar soporte de toolchain y formato BSP','compilar VMF y comparar'),
('P2','VPK v2',r'\bVPK_HEADER_VERSION\b|\bVPK_VERSION\b|\bCPackedStore\b|\bVPKFileHeader\b','vpklib; filesystem; public','Verificar version header y lectura/escritura','abrir VPK v1/v2; CRC'),
('P2','Límites BSP / brush / worldlights',r'\bMAX_MAP_BRUSHSIDES\b|\bMAX_MAP_WORLDLIGHTS\b|\bMAX_MAP_LEAFS\b','public/bspfile.h; engine; vbsp/vrad','Comparar valores y tipos binarios','BSP original; overflow controlado'),
('P2','HRTF',r'\bHRTF\b|\bSND_HRTF\b|\bSteamAudio\b|\bphonon\b','soundsystem; engine/audio; dependencias SDK','Confirmar backend local y llamadas','audio espacial real'),
('P2','XAudio2',r'\bIXAudio2\b|\bXAudio2Create\b|\bxaudio2\b','engine/audio; soundsystem; SDK','Verificar backend y configuración Windows x64','selección de dispositivo'),
('P2','D3D9Ex',r'\bIDirect3D9Ex\b|\bIDirect3DDevice9Ex\b|\bDirect3DCreate9Ex\b','materialsystem/shaderapidx9; engine; DX SDK','Verificar ruta de creación del device','device reset; alt-tab'),
('P2','Transporte Steam P2P',r'\bISteamNetworking\b|\bSendP2PPacket\b|\bSteamNetworkingSockets\b|\bSteamNetworkingMessages\b','engine; matchmaking; public/steam','Comparar implementación y versión SDK','LAN; P2P; reconexión'),
('P3','Scaleform',r'\bIScaleformUI\b|\bINCLUDE_SCALEFORM\b|\bScaleformUI\b','scaleformui; public; engine; game/client','Confirmar SDK y referencias activas','carga de módulo; UI si procede'),
('P3','Panorama',r'\bIPanoramaUIEngine\b|\bPanoramaUIEngine\b|\bpanorama_ui_engine\b|\bpanorama::','panorama; public; game/client; engine','Confirmar en referencia exacta; no asumir revisión posterior','factory y recursos si existen'),
('P3','Servicios externos / Nakama',r'\bCNakama\b|\bUSE_NAKAMA\b|\bNakamaSDK\b','game/shared/terror; SDK; runtime','Confirmar código y dependencias; no inventar RPC','autenticación y persistencia'),
('P3','Servicios externos / Discord',r'\bDiscordRPC\b|\bDiscord_UpdatePresence\b|\bDiscordSocial\b|\bdiscord::Client\b','game/shared; engine; terceros','Confirmar SDK y rutas activas','presencia y desconexión'),
('P3','Herramientas VBSP/VRAD/VVIS',r'\bEmitStaticProps\b|\bLoadBSPFile\b|\bWriteBSPFile\b|\bVRAD_Main\b','utils; public; engine; toolchain','Comparar formatos/limites y VPC','VMF de prueba, compat BSP'),
]
scopes=('game/client','game/server','game/shared','common','public','engine','materialsystem','soundsystem','filesystem','vpklib','matchmaking','scaleformui','panorama','utils/vbsp','utils/vrad','utils/vvis','studiorender','launcher','gcsdk','vscript','vgui2')
rg=shutil.which('rg')
assert rg
combined='|'.join('(?:'+x[2]+')' for x in spec)
patterns=[re.compile(x[2],re.I) for x in spec]
evidence={k:[collections.defaultdict(list) for _ in spec] for k in roots}
for k,r in roots.items():
    dirs=[p for p in scopes if (r/p).is_dir()]
    args=[rg,'--no-ignore','--no-heading','--line-number','--color','never','-i','--max-columns','600','--max-columns-preview','-g','*.cpp','-g','*.h','-g','*.hpp','-g','*.inc','-g','*.inl','-g','*.vpc','-g','*.vcxproj','-g','*.fxc','-g','*.proto','-g','!**/build*/**','-g','!**/generated_proto*/**','-g','!**/Debug/**','-g','!**/Release/**','-g','!**/x64/**','-g','!**/Win32/**',combined,*dirs]
    p=subprocess.run(args,cwd=r,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
    if p.returncode not in (0,1):raise RuntimeError((k,p.returncode,p.stderr[:1000]))
    for line in p.stdout.decode('utf-8','replace').splitlines():
        m=re.match(r'^(.+?):(\d+):(.*)$',line)
        if not m:continue
        path=m[1].replace('\\','/'); ln=int(m[2]); src=m[3].strip()
        for i,pat in enumerate(patterns):
            if pat.search(src):
                a=evidence[k][i][path]
                if len(a)<8:a.append({'linea':ln,'texto':src[:500]})
    print('evidence',k,sum(len(x) for x in evidence[k]),flush=True)
def example_paths(d):
    # Prefer interface/factory or functional source over generated metadata.
    return '; '.join(f'{p}:{v[0]["linea"]}' for p,v in sorted(d.items(),key=lambda x:(x[0].endswith(('.vpc','.vcxproj')),len(x[0]),x[0]))[:12])
rows=[]
for i,(prio,name,regex,deps,action,test) in enumerate(spec):
    c,l,t=[evidence[k][i] for k in roots]
    if name in ('GameUI011','GameConsole004'):state='parcial';note='Implementaciones restauradas y registradas; build/runtime sin validar al tomar la muestra.'
    elif not t and (c or l):state='pendiente de verificar';note='Sin coincidencia literal activa; investigar rutas equivalentes.'
    elif not c and not l and not t:state='pendiente de verificar';note='Sin coincidencia con los patrones de esta revisión; no demuestra ausencia.'
    else:state='pendiente de verificar';note='Coincidencias de fuente; equivalencia/ABI/registro efectivo y comportamiento todavía no evaluados.'
    active_regs=[p+':'+','.join(reg[p.lower()]) for p in t if p.lower() in reg]
    rows.append({'prioridad':prio,'componente':name,'estado':state,'CSGO_rutas':example_paths(c),'L4D2_rutas':example_paths(l),'TERROR_rutas':example_paths(t),'diferencia_observada':f'Archivos con coincidencia CSGO={len(c)} L4D2={len(l)} TERROR={len(t)}. '+note,'dependencias':deps,'accion':action,'prueba':test,'registro_vcxproj_TERROR':'; '.join(active_regs[:12]),'patron':regex})
with (out/'CSGO_L4D2_componentes_20261206.csv').open('x',encoding='utf-8-sig',newline='') as f:
    w=csv.DictWriter(f,fieldnames=rows[0].keys());w.writeheader();w.writerows(rows)
with (out/'CSGO_L4D2_evidencia_20261206.json').open('x',encoding='utf-8') as f:
    json.dump({'roots':{k:str(v) for k,v in roots.items()},'file_counts':{k:len(v) for k,v in tables.items()},'scope':scopes,'limitations':'Evidence sampled to 8 lines per path; exact tokens, not semantic equivalence, runtime or exhaustive method ABI. No decompilation. Project registration from active client/server XML only.', 'components':[{'row':rows[i], 'matches':{k:evidence[k][i] for k in roots}} for i in range(len(spec))]},f,ensure_ascii=False,indent=2)
print('componentes',len(rows),'union archivos',len(set().union(*[set(t) for t in tables.values()])),flush=True)
