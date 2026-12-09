"""Isolate map tools, fix obsolete compiler options, and use rebuilt x64 libs."""
from pathlib import Path
import xml.etree.ElementTree as E
ROOT=Path(__file__).resolve().parents[2]
URI='http://schemas.microsoft.com/developer/msbuild/2003'
N={'m':URI}
E.register_namespace('',URI)
header=ROOT/'utils/vmpi/threadhelpers.h'
text=header.read_text(encoding='latin-1')
if '#if defined(TERROR) && defined(_WIN64)' not in text:
    text=text.replace('#define SIZEOF_CS\t24', '#if defined(TERROR) && defined(_WIN64)\n#define SIZEOF_CS 40\n#else\n#define SIZEOF_CS\t24')
    text=text.replace('// sizeof( CRITICAL_SECTION )','// sizeof( CRITICAL_SECTION )\n#endif',1)
    header.write_text(text,encoding='latin-1')
for p in ROOT.rglob('*_maptools_terror.vcxproj'):
    if 'porting' in p.relative_to(ROOT).parts: continue
    tree=E.parse(p); root=tree.getroot()
    if p.parent.name=='vbsp':
        diagnostic=str(ROOT/'porting/tools/maptool_invalid_parameter.cpp')
        if not any(n.get('Include')==diagnostic for n in root.findall('.//m:ClCompile',N)):
            group=E.SubElement(root,'{'+URI+'}ItemGroup')
            item=E.SubElement(group,'{'+URI+'}ClCompile',{'Include':diagnostic})
            E.SubElement(item,'{'+URI+'}PrecompiledHeader').text='NotUsing'
    for node in root.findall('.//m:DebugInformationFormat',N): node.text='OldStyle'
    for node in root.findall('.//m:ClCompile/m:AdditionalOptions',N): node.text=(node.text or '').replace('/d2Zi+','')
    for node in root.findall('.//m:IntDir',N): node.text='$(ProjectDir)build_maptools\\$(Platform)\\$(Configuration)\\'
    for node in root.findall('.//m:OutDir',N): node.text='$(ProjectDir)build_maptools\\$(Platform)\\$(Configuration)\\'
    for node in root.findall('.//m:ClCompile/m:PreprocessorDefinitions',N):
        if p.parent.name=='libmad': node.text=node.text.replace('FPM_INTEL','FPM_64BIT')
        if p.parent.name=='vmpi' and 'CURL_STATICLIB' not in node.text: node.text='CURL_STATICLIB;'+node.text
    if p.parent.name=='vmpi':
        for node in root.findall('.//m:ClCompile/m:AdditionalIncludeDirectories',N):
            curl=str(ROOT.parent/'ps4tools/curl-8.23.0/include')
            if curl not in (node.text or ''): node.text=curl+';'+(node.text or '')
    if p.parent.name in ('vvis','vrad'):
        for node in root.findall('.//m:Link/m:AdditionalDependencies',N):
            old=str(ROOT/'porting/ps4/build/curl-host-ninja/lib/libcurl.lib')
            curl=str(ROOT/'porting/maptools_curl_mt/lib/libcurl_object.dir/Release/libcurl_object.lib')
            node.text=(node.text or '').replace(old,curl)
            if curl not in node.text: node.text=curl+';ws2_32.lib;crypt32.lib;wldap32.lib;normaliz.lib;'+node.text
            node.text=';'.join(s for s in node.text.split(';') if s!='ucrt.lib')
            if 'iphlpapi.lib' not in node.text: node.text='iphlpapi.lib;bcrypt.lib;'+node.text
    for node in root.findall('.//m:Library',N):
        inc=node.get('Include','').replace('\\','/')
        name=inc.split('/')[-1]
        if name.lower()=='zlib.lib': name='libz.lib'
        if name in ('fgdlib.lib','libmad.lib','lzma.lib','vmpi.lib','libz.lib') or (ROOT/'runtime/lib/x64'/name).is_file():
            node.set('Include',str(ROOT/'runtime/lib/x64'/name))
    tree.write(p,encoding='utf-8',xml_declaration=True)
    print(p.relative_to(ROOT))
