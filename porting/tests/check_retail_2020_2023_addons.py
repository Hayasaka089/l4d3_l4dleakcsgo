from pathlib import Path
import json
root=Path(__file__).resolve().parents[2]
def read(p): return (root/p).read_text(encoding='latin1')
def require(p,*terms):
 s=read(p)
 for t in terms: assert t in s,(p,t)
 return s
s=require('game/server/vscript_server.cpp','now.tm_mon + 1','now.tm_year + 1900','now.tm_wday','now.tm_yday','now.tm_isdst','if ( modifiers && *modifiers ) criteria.Merge(modifiers)','entity->MyInfectedPointer()','TheNextBots().ForEachBot(rush)','FindFileAbsoluteList(clear','FindFileAbsoluteList(encrypted','VScriptServerCompileScriptInternal(scriptName, false, file)','VScriptServerRunAddonScripts( "mapspawn_addon", NULL )')
for n in ['LocalTime','QueueSpeak','RushVictim','ForceVersusStart','ForceSurvivalStart','ForceScavengeStart']:
 assert 'ScriptRetail_'+n+', "'+n+'"' in s,n
require('game/server/terror/director.cpp','VScriptServerRunAddonScripts("director_base_addon"','VScriptServerRunAddonScripts("scriptedmode_addon"')
require('game/server/rr_scriptbridge.cpp','VScriptServerRunAddonScripts("response_testbed_addon"')
require('game/server/terror/director_challenge.cpp','"Inflictor", ToHScript( inputInfo.GetInflictor() )')
require('game/server/terror/terrorplayerresponses.cpp','campaign <= 14','"l4d2_%d"','"Chapter"','"TankActive", TheDirector->IsTankInPlay()')
j=json.loads(read('porting/VSCRIPT_RETAIL_2026_API_DIFF.json'))
assert j['retail_2020_12_global_inventory']['count']==6
assert len(j['tls_addon_script_hooks']['implemented'])==4
print('PASS: December 2020 globals, Talker, Inflictor and addon hooks (static source checks only)')
