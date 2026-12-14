from pathlib import Path
import re
base='game/server/terror/'
D={}
def get(p):
 if p not in D:
  r=Path(p).read_bytes(); D[p]=[r,r.decode('latin1').replace('\r\n','\n')]
 return D[p][1]
def put(p,s): D[p][1]=s
def sub(p,a,b):
 s=get(p); assert a in s,(p,a); put(p,s.replace(a,b))
def define(p,name,new=''):
 s=get(p); pat=r'(?m)^(?:static )?ConVar '+re.escape(name)+r'\s*\([^;]*?\);\n'; assert len(re.findall(pat,s))==1,(p,name); put(p,re.sub(pat,lambda m:new+'\n' if new else '',s))
def ext(p,n): sub(p,'extern ConVar '+n+';\n','')
p=base+'terrorplayer.cpp'; t=base+'terrorplayerthinks.cpp'; s=base+'abilities/tongueserver.cpp'; l=base+'ledgegrab.cpp'; d=base+'director.cpp'; i=base+'director_itemmanager.cpp'; z=base+'zombiebot/zombiebotlocomotion.cpp'
profile={}
def register(n,v): profile[n]=v
for f,a,b,n,v in [(p,'z_pounce_damage_delay_apocalypse','ZombiePounceDamageDelay','z_pounce_damage_delay','0.45'),(t,'z_pounce_damage_interval_apocalypse','ZombiePounceDamageInterval','z_pounce_damage_interval','0.35'),(p,'z_jockey_ride_damage_interval_apocalypse','ZombieJockeyRideDamageInterval','z_jockey_ride_damage_interval','0.65'),(t,'z_jockey_ride_damage_interval_apocalypse','ZombieJockeyRideDamageInterval','z_jockey_ride_damage_interval','0.65'),(t,'z_choke_damage_interval_apocalypse','TongueChokeDamageInterval','tongue_choke_damage_interval','0.65'),(s,'z_choke_damage_interval_apocalypse','TongueChokeDamageInterval','tongue_choke_damage_interval','0.65')]:
 sub(f,'( IsApocalypseDifficulty() ? '+a+'.GetFloat() : '+b+'.GetFloat() )',b+'.GetFloat()'); register(n,v)
for f,ns in [(p,['z_pounce_damage_delay_apocalypse','z_pounce_damage_interval_apocalypse','z_jockey_ride_damage_interval_apocalypse','z_charger_pound_damage_factor_apocalypse']),(s,['z_choke_damage_interval_apocalypse']),(t,['z_smoker_choke_damage_factor_apocalypse'])]:
 for n in ns: define(f,n)
for n in ['z_pounce_damage_interval_apocalypse','z_jockey_ride_damage_interval_apocalypse','z_choke_damage_interval_apocalypse']: ext(t,n)
sub(t,'z_smoker_choke_damage_factor_apocalypse.GetFloat()','4.0f')
src=get(p); a=src.index('float flDamage = z_charger_pound_dmg.GetFloat();'); b=src.index('pVictim->TakeDamage( damage );',a); indent=src[src.rfind('\n',0,b)+1:b]; put(p,src[:a]+'CTakeDamageInfo damage( this, this, z_charger_pound_dmg.GetFloat(), DMG_CLUB );\n'+indent+src[b:]); register('z_charger_pound_dmg','45')
for f,n in [('hunter/hunterbehavior/hunterlungeatvictim.cpp','hunter_reaction_delay_apocalypse'),('jockey/jockeybehavior/jockeyleap.cpp','jockey_reaction_delay_apocalypse'),('charger/chargerbehavior/chargerchargeatvictim.cpp','charger_reaction_delay_apocalypse'),('boomer/boomerbehavior/boomervomitonvictim.cpp','boomer_vomit_aim_dot_apocalypse')]:
 f=base+'zombieplayerbot/'+f; define(f,n); sub(f,n+'.GetFloat()','0.85f' if 'boomer' in n else '0.03f')
# existing rear factor
define(p,'z_apocalypse_common_rear_scale'); sub(p,'IsApocalypseDifficulty() ? z_apocalypse_common_rear_scale.GetFloat() : ZombieHitFromBehindFactor.GetFloat()','ZombieHitFromBehindFactor.GetFloat()'); register('z_hit_from_behind_factor','1')
# generalized convars for genuinely new behavior
def general(f,old,new,default,value,description,flags='FCVAR_RELEASE',bounds=''):
 define(f,old,'static ConVar '+new+'( "'+new+'", "'+default+'", '+flags+', "'+description+'"'+bounds+' );')
 register(new,value)
def names(f,old,new): sub(f,old,new)
for old,new in [('z_apocalypse_smoker_ledge_grab','z_smoker_ledge_grab'),('z_apocalypse_jockey_ledge_grab','z_jockey_ledge_grab')]:
 define(p,old,'ConVar '+new+'( "'+new+'", "1", FCVAR_RELEASE, "Allow captured survivors to grab ledges" );'); names(p,old,new); names(l,old,new); register(new,'0')
for f in [p,l]: sub(f,'if ( IsApocalypseDifficulty() && ( (','if ( ( (')
general(p,'z_apocalypse_special_damage_scale','z_special_damage_scale','1','1.25','Special infected damage multiplier against survivors, excluding Tank, Witch and acid',bounds=', true, 0.0f, true, 10.0f')
names(p,'z_apocalypse_special_damage_scale','z_special_damage_scale'); sub(p,'if ( IsApocalypseDifficulty() && IsOnASurvivorTeam() && specialAttacker &&','if ( IsOnASurvivorTeam() && specialAttacker &&')
for old,new,default,v,desc,bounds in [('z_spitter_dps_scale_apocalypse','spit_damage_scale','1','1.75','Acid damage multiplier against survivors',', true, 0.0f, true, 10.0f'),('z_spitter_incap_scale_apocalypse','spit_incap_damage_scale','-1','0.5','Acid damage multiplier against pinned survivors; -1 uses the original flat damage',', true, -1.0f, true, 1.0f'),('z_spitter_bot_scale_apocalypse','spit_bot_damage_scale','0.5','0.75','Acid damage multiplier against survivor bots',', true, 0.0f, true, 1.0f')]:
 general(p,old,new,default,v,desc,bounds=bounds); names(p,old,new)
define(p,'z_spitter_mob_min_scale_apocalypse')
sub(p,'const bool apocalypseAcid = IsApocalypseDifficulty() && IsOnASurvivorTeam();','const bool survivorAcid = IsOnASurvivorTeam();')
sub(p,'if ( apocalypseAcid )\n\t\t\t\tinfo.ScaleDamage( spit_incap_damage_scale.GetFloat() );','if ( survivorAcid && spit_incap_damage_scale.GetFloat() >= 0.0f )\n\t\t\t\tinfo.ScaleDamage( spit_incap_damage_scale.GetFloat() );')
sub(p,'apocalypseAcid','survivorAcid')
sub(p,'flSpitDamageMinScale = z_spitter_mob_min_scale_apocalypse.GetFloat();','flSpitDamageMinScale = spit_scaling_min_scale.GetFloat();'); register('spit_scaling_min_scale','0.75')
# melee override retains original fallback for all difficulties
general(p,'survivor_melee_friendly_fire_factor_apocalypse','survivor_melee_friendly_fire_factor','-1','0.2','Melee friendly fire multiplier; -1 uses original difficulty factors','FCVAR_CHEAT',', true, -1.0f, true, 1.0f')
src=get(p); a=src.index('case DIFFICULTY_APOCALYPSE:',src.index('bool bIsMelee = ( info.GetDamageType() & DMG_MELEE )')); a=src.index('case DIFFICULTY_APOCALYPSE:',a+1); end=src.index('break;',a)+len('break;'); indent=src[src.rfind('\n',0,a)+1:a]; start=src.rfind('switch ( GetSelectedDifficulty() )',0,a); si=src[src.rfind('\n',0,start)+1:start]; src=src[:a]+src[end:]; # remove old case; add Apoc to normal fallback
# remove preceding whitespace-only line and insert case adjacent expert
mark='case DIFFICULTY_IMPOSSIBLE:'
idx=src.index(mark,start); idx+=len(mark); src=src[:idx]+'\n'+indent+'case DIFFICULTY_APOCALYPSE:'+src[idx:]
src=src[:start]+'if ( survivor_melee_friendly_fire_factor.GetFloat() >= 0.0f )\n'+si+'\tscale *= survivor_melee_friendly_fire_factor.GetFloat();\n'+si+'else '+src[start:]
put(p,src)
# tank toggle, no difficulty-specific gate
define(d,'z_apocalypse_tank_instant_kill','ConVar tank_punch_instant_kill( "tank_punch_instant_kill", "0", FCVAR_RELEASE, "Direct Tank punches kill survivors." );')
for f in [d,p]:
 names(f,'z_apocalypse_tank_instant_kill','tank_punch_instant_kill'); sub(f,'IsApocalypseDifficulty() && tank_punch_instant_kill.GetBool()','tank_punch_instant_kill.GetBool()')
register('tank_punch_instant_kill','1')
# general director knobs preserve script overrides
define(d,'z_apocalypse_special_respawn_scale'); sub(d,'if ( IsApocalypseDifficulty() )\n\t\trespawnInterval *= z_apocalypse_special_respawn_scale.GetFloat() * GetApocalypsePressureIntervalScale();','respawnInterval *= GetPressureIntervalScale();'); register('director_special_respawn_interval','33.75')
general(d,'z_apocalypse_common_damage','z_common_attack_damage_override','0','24','Common damage against survivors override; 0 uses stock difficulty rules',bounds=', true, 0.0f, true, 1000.0f')
sub(d,'if ( IsApocalypseDifficulty() && target && target->IsOnASurvivorTeam() )\n\t\treturn z_apocalypse_common_damage.GetFloat();','if ( target && target->IsOnASurvivorTeam() && z_common_attack_damage_override.GetFloat() > 0.0f )\n\t\treturn z_common_attack_damage_override.GetFloat();')
general(d,'director_apocalypse_pressure_min_interval_scale','director_pressure_min_interval_scale','1','0.60','Minimum spawn interval scale at critical survivor health',bounds=', true, 0.25f, true, 1.0f')
names(d,'director_apocalypse_pressure_min_interval_scale','director_pressure_min_interval_scale')
names(d,'director_apocalypse_pressure_health','director_pressure_health'); sub(d,'Apocalyptic pressure increases','pressure increases'); names(d,'GetApocalypsePressureIntervalScale','GetPressureIntervalScale')
sub(d,'static float GetPressureIntervalScale()\n{','static float GetPressureIntervalScale()\n{\n\tif ( director_pressure_min_interval_scale.GetFloat() >= 1.0f )\n\t\treturn 1.0f;')
for which in ['Min','Max']:
 for mode in ['Easy','Normal','Hard','Expert']:
  sub(d,'DirectorPrivate_ZombieMobSpawn'+which+'Time'+mode+'.GetFloat();','DirectorPrivate_ZombieMobSpawn'+which+'Time'+mode+'.GetFloat() * GetPressureIntervalScale();')
for old,new,v,desc in [('director_apocalypse_kit_chance','director_kit_spawn_chance','0.25','Chance to retain an unnamed first aid kit spawn'),('director_apocalypse_pills_density','director_medicine_density_scale','0.45','Scale for pill and adrenaline population'),('director_apocalypse_ammo_density','director_ammo_density_scale','0.5','Scale for ammo population')]:
 general(i,old,new,'1',v,desc,bounds=', true, 0.0f, true, 1.0f'); names(i,old,new)
sub(i,'apocalypse ? director_medicine_density_scale.GetFloat() : 1.0f','director_medicine_density_scale.GetFloat()'); sub(i,'apocalypse ? director_ammo_density_scale.GetFloat() : 1.0f','director_ammo_density_scale.GetFloat()')
sub(i,'if ( apocalypse )\n\t\t{\n\t\t\t// Leave named entities','if ( apocalypse || director_kit_spawn_chance.GetFloat() < 1.0f )\n\t\t{\n\t\t\t// Leave named entities')
sub(i,'if ( director_kit_spawn_chance.GetFloat() <= random->RandomFloat( 0.0f, 1.0f ) )','if ( director_kit_spawn_chance.GetFloat() < 1.0f && director_kit_spawn_chance.GetFloat() <= random->RandomFloat( 0.0f, 1.0f ) )')
general(z,'z_apocalypse_common_speed','z_common_run_speed_override','0','225','Common infected running speed override; 0 uses normal randomized speed',bounds=', true, 0.0f, true, 500.0f')
sub(z,'IsApocalypseDifficulty() ? z_apocalypse_common_speed.GetFloat() : m_maxRunSpeed','z_common_run_speed_override.GetFloat() > 0.0f ? z_common_run_speed_override.GetFloat() : m_maxRunSpeed')
f='game/shared/terror/terrorshared.cpp'
rows='\n'.join('\t\t\t{ "'+k+'", "'+v+'" },' for k,v in profile.items())
sub(f,'\tif ( gameeventmanager )\n\t{\n\t\tIGameEvent * event = gameeventmanager->CreateEvent( "difficulty_changed" );','''	// Apply a difficulty profile to existing/general gameplay controls.
	// Leave ordinary difficulty transitions alone; restore defaults on leaving Apocalypse.
	if ( ( oldDifficulty == DIFFICULTY_APOCALYPSE ) != ( newDifficulty == DIFFICULTY_APOCALYPSE ) )
	{
		static const struct { const char *name; const char *apocalypseValue; } profile[] =
		{
'''+rows+'''
		};
		for ( int i = 0; i < ARRAYSIZE( profile ); ++i )
		{
			ConVarRef setting( profile[i].name, true );
			if ( setting.IsValid() )
				setting.SetValue( newDifficulty == DIFFICULTY_APOCALYPSE ? profile[i].apocalypseValue : setting.GetDefault() );
		}
	}

	if ( gameeventmanager )
	{
		IGameEvent * event = gameeventmanager->CreateEvent( "difficulty_changed" );''')
# all changes are staged in memory until all exact matches pass
for f,(r,v) in D.items():
 Path(f).write_bytes((v.replace('\n','\r\n') if b'\r\n' in r else v).encode('latin1')); print('updated',f)

