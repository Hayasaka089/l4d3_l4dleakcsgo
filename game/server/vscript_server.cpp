//========== Copyright © 2008, Valve Corporation, All rights reserved. ========
//
// Purpose:
//
//=============================================================================

#include "cbase.h"
#ifdef TERROR
#include "terror/SIWIManager/siwi_manager.h"
#endif
#include "vscript_server.h"
#include "icommandline.h"
#include "tier1/utlbuffer.h"
#include "tier1/fmtstr.h"
#include "filesystem.h"
#include "eventqueue.h"
#include "characterset.h"
#include "isaverestore.h"
#include "gameeventlistener.h"
#include "vscript_utils.h"
#include "mapentities.h"
#include "functorutils.h"
#include "zombiemanager.h"
#include "weapons/basebackpackitem.h"
#include "weapons/terrorweapon.h"
#include "director_tactical.h"
#include "zombiebot/infected/infected.h"
#include "rr_scriptbridge.h"
#include "gameinterface.h"
#include "terrorfunctorutils.h"
#include "weapons/spitterprojectile.h"
#include "weapons/molotovprojectile.h"


//#include "client.h"       // for attempt at host_say - but the prototype there is actually wrong for this branch... investigate!

#ifdef TERROR
#include "director.h"
#include "director_challenge.h"
#include "l4d2_addon_paths.h"
#include "director_versus.h"
#include "director_survival.h"
#include "director_scavenge.h"
#include "nextbotmanager.h"
#include "ai_speechqueue.h"
#include <time.h>
#include "triggers.h"
#include "terrornav.h"
#include "terrorgamerules.h"
#include "sendproxy.h"
#include "particle_parse.h"
#include "enginecallback.h"
#include "networkstringtable_gamedll.h"
#include "ai_criteria.h"
#include "debugoverlay_shared.h"
#include "engine/IEngineSound.h"
#include "shake.h"
extern INetworkStringTable *g_pStringTableParticleEffectNames;
#endif
#if defined( _WIN32 ) || defined ( POSIX )
#include "vscript_server_nut.h"
#endif

IScriptVM * g_pScriptVM;
extern ScriptClassDesc_t * GetScriptDesc( CBaseEntity * );

extern CServerGameDLL g_ServerGameDLL;


ConVar script_attach_debugger_at_startup( "script_attach_debugger_at_startup", "0" );
ConVar script_break_in_native_debugger_on_error( "script_break_in_native_debugger_on_error", "0" );

/// Exposes convars to script
class CScriptConvarAccessor
{
public:
	ScriptVariant_t GetFloat( const char *cvar );
	ScriptVariant_t GetStr( const char *cvar );
	const char *GetClientConvarValue( const char *cvar, int entindex );
	void SetValue( const char *cvar, ScriptVariant_t value );
	
};
CScriptConvarAccessor g_ScriptConvars;

ScriptVariant_t CScriptConvarAccessor::GetFloat( const char *cvar )
{
	ConVarRef cref( cvar );
	if ( cref.IsValid() )
	{
		return cref.GetFloat();
	}
	else
	{
		return ScriptVariant_t(); // default ctor is NULL
	}
}

ScriptVariant_t CScriptConvarAccessor::GetStr( const char *cvar )
{
	ConVarRef cref( cvar );
	if ( cref.IsValid() )
	{
		return cref.GetString();
	}
	else
	{
		return ScriptVariant_t(); // default ctor is NULL
	}
}

const char *CScriptConvarAccessor::GetClientConvarValue( const char *cvar, int entindex )
{
	return engine->GetClientConVarValue( entindex, cvar );
}

void CScriptConvarAccessor::SetValue( const char *cvar, ScriptVariant_t value )
{
	ConVarRef cref( cvar );
	if ( cref.IsValid() )
	{
		switch( value.GetType() )
		{
		case FIELD_BOOLEAN:
			cref.SetValue( (bool)value );
			break;
		case FIELD_INTEGER:
#ifdef TERROR
		case FIELD_INTEGER64:
		case FIELD_SHORT:
		case FIELD_UINT:
		case FIELD_UINT64:
#endif
			cref.SetValue( (int)value );
			break;
		case FIELD_FLOAT:
#ifdef TERROR
		case FIELD_FLOAT64:
#endif
			cref.SetValue( (float)value );
			break;
		case FIELD_CSTRING:
			cref.SetValue( (const char *)value );
			break;
		default:
			Warning( "%s.SetValue() unsupported value type %s\n", cvar, ScriptFieldTypeName( value.GetType() ) );
		}
	}
}

BEGIN_SCRIPTDESC_ROOT_NAMED( CScriptConvarAccessor, "Convars", SCRIPT_SINGLETON "Access to convar functions" )
DEFINE_SCRIPTFUNC( GetFloat, "GetFloat(name) : returns the convar as a float. May return null if no such convar." )
DEFINE_SCRIPTFUNC( GetStr, "GetFloat(name) : returns the convar as a string. May return null if no such convar." )
DEFINE_SCRIPTFUNC( GetClientConvarValue, "GetClientConvarValue(name) : returns the convar value for the entindex as a string." )
DEFINE_SCRIPTFUNC( SetValue, "SetValue(name, value) : sets the value of the convar. Supported types are bool, int, float, string." )
END_SCRIPTDESC()

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
class CScrollingScreenOverlay
{
public:
	CScrollingScreenOverlay( float x = 0.01, float y = 0.0, float duration = FLT_MAX, int iFirstLine = 1, int nLines = 50, int r = 255, int g = 255, int b = 255 );

	void SetXY( float x, float y );
	void SetTextDuration( float duration );
	void SetFirstLine( int iFirstLine );
	void SetNumLines( int nLines );

	void AddText( const char *pszText, int r, int g, int b );
	void AddText( const char *pszText );

	void Clear();

	void Draw();

private:
	struct TextLine_t
	{
		CUtlString m_text;
		float m_time;
		int m_r, m_g, m_b;
	};

	CUtlLinkedList< TextLine_t > m_Text;
	float m_x, m_y;
	float m_duration;
	int m_iFirstLine;
	int m_nLines;
	int m_r, m_g, m_b;
};

CScrollingScreenOverlay::CScrollingScreenOverlay( float x, float y, float duration, int iFirstLine, int nLines, int r, int g, int b ) :
	m_x( x ),
	m_y( y ),
	m_duration( duration ),
	m_iFirstLine( iFirstLine ),
	m_nLines( nLines ), 
	m_r( r ), 
	m_g( g ),
	m_b( b )
{
}

void CScrollingScreenOverlay::SetXY( float x, float y )
{
	m_x = x;
	m_y = y;
}

void CScrollingScreenOverlay::SetTextDuration( float duration )
{
	m_duration = duration;
}

void CScrollingScreenOverlay::SetFirstLine( int iFirstLine )
{
	m_iFirstLine = iFirstLine;
}

void CScrollingScreenOverlay::SetNumLines( int nLines )
{
	m_nLines = nLines;
}

void CScrollingScreenOverlay::AddText( const char *pszText, int r, int g, int b )
{
	while ( m_Text.Count() && m_Text.Count() >= m_nLines )
	{
		m_Text.Remove( m_Text.Head() );
	}
	int iNew = m_Text.AddToTail();
	m_Text[iNew].m_text = pszText;
	m_Text[iNew].m_time = gpGlobals->curtime;
	m_Text[iNew].m_r = r;
	m_Text[iNew].m_g = g;
	m_Text[iNew].m_b = b;
}

void CScrollingScreenOverlay::AddText( const char *pszText )
{
	AddText( pszText, m_r, m_g, m_b );
}

void CScrollingScreenOverlay::Clear()
{
	m_Text.RemoveAll();
}

void CScrollingScreenOverlay::Draw()
{
	if ( developer.GetBool() )
	{
		int line = m_iFirstLine;
		int i;
		int alpha;
		float age;

		while ( ( i = m_Text.Head() ) != m_Text.InvalidIndex() )
		{
			age = gpGlobals->curtime - m_Text[i].m_time;

			if ( age >= m_duration )
			{
				m_Text.Remove( m_Text.Head() );
			}
			else
			{
				break;
			}
		}

		CFmtStrN<1024> msg;
		float msgTime;
		for ( int i = m_Text.Head(); i != m_Text.InvalidIndex(); i = m_Text.Next( i ) )
		{
			msgTime = m_Text[i].m_time;
			age = gpGlobals->curtime - msgTime;
			if ( age <= m_duration - 1.0f )
			{
				alpha = 255;
			}
			else
			{
				alpha = 255 * ( m_duration - age );
			}
			
			msg.sprintf( "(%0.2f): %s", msgTime, m_Text[i].m_text.operator const char *() );
			NDebugOverlay::ScreenTextLine( m_x, m_y, line++, msg, m_Text[i].m_r, m_Text[i].m_g, m_Text[i].m_b, alpha, NDEBUG_PERSIST_TILL_NEXT_SERVER );
		}
	}
}


CScrollingScreenOverlay g_ScriptErrorScreenOverlay( 0.01, 0.0, 20.0f, 14, 30, 255, 0, 0 );

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
bool VScriptServerScriptErrorFunc( ScriptErrorLevel_t /*eLevel*/, const char *pszText )
{
	if ( script_break_in_native_debugger_on_error.GetBool() )
	{
		DebuggerBreakIfDebugging();
		script_break_in_native_debugger_on_error.SetValue( "0" );
	}
	if ( developer.GetBool() )
	{
		char szTemp[1024];
		V_strncpy( szTemp, pszText, ARRAYSIZE(szTemp) );

		char *pszCurrent = szTemp;
		char *pszNewline = pszCurrent;

		while ( *pszCurrent )
		{
			while ( *pszNewline )
			{
				if ( *pszNewline == '\n' )
				{
					*pszNewline++ = 0;
					break;
				}
				pszNewline++;
			}
			g_ScriptErrorScreenOverlay.AddText( pszCurrent );
			pszCurrent = pszNewline;
		}
	}
	return true;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
class CScriptEntityIterator
{
public:
	HSCRIPT First() { return Next(NULL); }

	HSCRIPT Next( HSCRIPT hStartEntity )
	{
		return ToHScript( gEntList.NextEnt( ToEnt( hStartEntity ) ) );
	}

	HSCRIPT FindByClassname( HSCRIPT hStartEntity, const char *szName )
	{
		return ToHScript( gEntList.FindEntityByClassname( ToEnt( hStartEntity ), szName ) );
	}

	HSCRIPT FindByName( HSCRIPT hStartEntity, const char *szName )
	{
		return ToHScript( gEntList.FindEntityByName( ToEnt( hStartEntity ), szName ) );
	}

	HSCRIPT FindInSphere( HSCRIPT hStartEntity, const Vector &vecCenter, float flRadius )
	{
		return ToHScript( gEntList.FindEntityInSphere( ToEnt( hStartEntity ), vecCenter, flRadius ) );
	}

	HSCRIPT FindByTarget( HSCRIPT hStartEntity, const char *szName )
	{
		return ToHScript( gEntList.FindEntityByTarget( ToEnt( hStartEntity ), szName ) );
	}

	HSCRIPT FindByModel( HSCRIPT hStartEntity, const char *szModelName )
	{
		return ToHScript( gEntList.FindEntityByModel( ToEnt( hStartEntity ), szModelName ) );
	}

	HSCRIPT FindByNameNearest( const char *szName, const Vector &vecSrc, float flRadius )
	{
		return ToHScript( gEntList.FindEntityByNameNearest( szName, vecSrc, flRadius ) );
	}

	HSCRIPT FindByNameWithin( HSCRIPT hStartEntity, const char *szName, const Vector &vecSrc, float flRadius )
	{
		return ToHScript( gEntList.FindEntityByNameWithin( ToEnt( hStartEntity ), szName, vecSrc, flRadius ) );
	}

	HSCRIPT FindByClassnameNearest( const char *szName, const Vector &vecSrc, float flRadius )
	{
		return ToHScript( gEntList.FindEntityByClassnameNearest( szName, vecSrc, flRadius ) );
	}

	HSCRIPT FindByClassnameWithin( HSCRIPT hStartEntity , const char *szName, const Vector &vecSrc, float flRadius )
	{
		return ToHScript( gEntList.FindEntityByClassnameWithin( ToEnt( hStartEntity ), szName, vecSrc, flRadius ) );
	}

private:
} g_ScriptEntityIterator;

BEGIN_SCRIPTDESC_ROOT_NAMED( CScriptEntityIterator, "CEntities", SCRIPT_SINGLETON "The global list of entities" )
	DEFINE_SCRIPTFUNC( First, "Begin an iteration over the list of entities" )
	DEFINE_SCRIPTFUNC( Next, "Continue an iteration over the list of entities, providing reference to a previously found entity" )
	DEFINE_SCRIPTFUNC( FindByClassname, "Find entities by class name. Pass 'null' to start an iteration, or reference to a previously found entity to continue a search"  )
	DEFINE_SCRIPTFUNC( FindByName, "Find entities by name. Pass 'null' to start an iteration, or reference to a previously found entity to continue a search"  )
	DEFINE_SCRIPTFUNC( FindInSphere, "Find entities within a radius. Pass 'null' to start an iteration, or reference to a previously found entity to continue a search"  )
	DEFINE_SCRIPTFUNC( FindByTarget, "Find entities by targetname. Pass 'null' to start an iteration, or reference to a previously found entity to continue a search"  )
	DEFINE_SCRIPTFUNC( FindByModel, "Find entities by model name. Pass 'null' to start an iteration, or reference to a previously found entity to continue a search"  )
	DEFINE_SCRIPTFUNC( FindByNameNearest, "Find entities by name nearest to a point."  )
	DEFINE_SCRIPTFUNC( FindByNameWithin, "Find entities by name within a radius. Pass 'null' to start an iteration, or reference to a previously found entity to continue a search"  )
	DEFINE_SCRIPTFUNC( FindByClassnameNearest, "Find entities by class name nearest to a point."  )
	DEFINE_SCRIPTFUNC( FindByClassnameWithin, "Find entities by class name within a radius. Pass 'null' to start an iteration, or reference to a previously found entity to continue a search"  )
END_SCRIPTDESC()

class CVScriptGameEventListener : public CGameEventListener
{
public:
	virtual void FireGameEvent( IGameEvent *event );
	
	void RunGameEventCallbacks( const char* szName, HSCRIPT params );

	void Init();
	void CollectGameEventCallbacksInScope( HSCRIPT scope );

private:

	HSCRIPT m_RunGameEventCallbacksFunc;
	HSCRIPT m_CollectGameEventCallbacksFunc;
};

CVScriptGameEventListener g_VScriptGameEventListener;

void CVScriptGameEventListener::Init()
{
	m_RunGameEventCallbacksFunc = INVALID_HSCRIPT;
	m_CollectGameEventCallbacksFunc = INVALID_HSCRIPT;
}
void CVScriptGameEventListener::FireGameEvent( IGameEvent *event )
{
	// Pass all keyvales as a table of parameters
	if ( !g_pScriptVM || !event )
		return;
	IScriptVM *vm = g_pScriptVM;
	ScriptVariant_t params;
	vm->CreateTable( params );
	class CEventFields : public IGameEventVisitor2
	{
	public:
		CEventFields( IScriptVM *vm, HSCRIPT table, IGameEvent *event ) : m_vm(vm), m_table(table), m_event(event) {}
		bool VisitString( const char *key, const char *value ) OVERRIDE { if ( !m_event->IsEmpty(key) ) m_vm->SetValue(m_table,key,value); return true; }
		bool VisitFloat( const char *key, float value ) OVERRIDE { if ( !m_event->IsEmpty(key) ) m_vm->SetValue(m_table,key,value); return true; }
		bool VisitInt( const char *key, int value ) OVERRIDE { if ( !m_event->IsEmpty(key) ) m_vm->SetValue(m_table,key,value); return true; }
		bool VisitBool( const char *key, bool value ) OVERRIDE { if ( !m_event->IsEmpty(key) ) m_vm->SetValue(m_table,key,value); return true; }
	private:
		IScriptVM *m_vm;
		HSCRIPT m_table;
		IGameEvent *m_event;
	} fields( vm, params, event );
	event->ForEventData( &fields );
	RunGameEventCallbacks( event->GetName(), params );
	if ( g_pScriptVM == vm )
		vm->ReleaseValue( params );
}

// Calls a squirrel func (see vscript_server.nut) to call each
// registered script function associated with this game event.
void CVScriptGameEventListener::RunGameEventCallbacks( const char* szName, HSCRIPT params )
{
	Assert( szName );
	if ( !szName )
		return;

	if ( m_RunGameEventCallbacksFunc == INVALID_HSCRIPT )
		m_RunGameEventCallbacksFunc = g_pScriptVM->LookupFunction( "__RunGameEventCallbacks" );

	if ( m_RunGameEventCallbacksFunc )
	{
		g_pScriptVM->Call( m_RunGameEventCallbacksFunc, NULL, true, NULL, szName, params );
	}
}

void CVScriptGameEventListener::CollectGameEventCallbacksInScope( HSCRIPT scope )
{
	if ( m_CollectGameEventCallbacksFunc == INVALID_HSCRIPT )
		m_CollectGameEventCallbacksFunc = g_pScriptVM->LookupFunction( "__CollectGameEventCallbacks" );

	if ( m_CollectGameEventCallbacksFunc )
	{
		g_pScriptVM->Call( m_CollectGameEventCallbacksFunc, NULL, true, NULL, scope );
	}
}

#ifdef TERROR
// Retail 2022-09-09: expose the existing model lookup and precache result.
static int Script_GetModelIndex( const char *pszModel )
{
    return pszModel && *pszModel ? modelinfo->GetModelIndex( pszModel ) : -1;
}
static int Script_PrecacheModel( const char *pszModel )
{
    return pszModel && *pszModel ? CBaseEntity::PrecacheModel( pszModel ) : -1;
}
static bool Script_IsModelPrecached( const char *pszModel )
{
    return pszModel && *pszModel && engine->IsModelPrecached( pszModel );
}

static void ScriptTLS_DebugDrawBoxAngles( const Vector &origin, const Vector &mins, const Vector &maxs, const QAngle &angles, const Vector &rgb, int alpha, float duration )
{
    if ( !origin.IsValid() || !mins.IsValid() || !maxs.IsValid() || !angles.IsValid() || !rgb.IsValid() || !IsFinite(duration) || duration < 0.0f ) return;
    NDebugOverlay::BoxAngles( origin, mins, maxs, angles, (int)clamp(rgb.x,0.0f,255.0f), (int)clamp(rgb.y,0.0f,255.0f), (int)clamp(rgb.z,0.0f,255.0f), clamp(alpha,0,255), duration );
}

static void ScriptTLS_ClientPrint( HSCRIPT hPlayer, int dest, const char *message )
{
    if ( !message || dest < HUD_PRINTNOTIFY || dest > HUD_PRINTTALK_BOLD ) return;
    if ( !IsValid( hPlayer ) ) { UTIL_ClientPrintAll( dest, message ); return; }
    CBasePlayer *player = ToBasePlayer( ToEnt(hPlayer) );
    if ( player && !player->IsMarkedForDeletion() ) ClientPrint( player, dest, message );
}

static void ScriptTLS_PrecacheSound( const char *name )
{
    if ( name && *name ) CBaseEntity::PrecacheSound( name );
}

static bool ScriptTLS_IsSoundPrecached( const char *name )
{
    return name && *name && enginesound->IsSoundPrecached( name );
}

static float ScriptTLS_GetSoundDuration( const char *name, const char *model )
{
    return name && *name ? CBaseEntity::GetSoundDuration( name, model ? model : "" ) : 0.0f;
}

static void ScriptTLS_EmitAmbientSoundOn( const char *name, float volume, int level, int pitch, HSCRIPT handle )
{
    CBaseEntity *ent = ToEnt( handle );
    if ( !ent || ent->IsMarkedForDeletion() || !name || !*name || !IsFinite(volume) ) return;
    UTIL_EmitAmbientSound( ent->entindex(), ent->GetAbsOrigin(), name, clamp(volume,0.0f,1.0f), (soundlevel_t)clamp(level,0,255), 0, clamp(pitch,1,255) );
}

static void ScriptTLS_StopAmbientSoundOn( const char *name, HSCRIPT handle )
{
    CBaseEntity *ent = ToEnt( handle );
    if ( ent && !ent->IsMarkedForDeletion() && name && *name ) UTIL_EmitAmbientSound( ent->entindex(), ent->GetAbsOrigin(), name, 0.0f, SNDLVL_NONE, SND_STOP, PITCH_NORM );
}

static void ScriptTLS_SetFakeClientConVarValue( HSCRIPT handle, const char *cvar, const char *value )
{
    CBasePlayer *player = ToBasePlayer( ToEnt( handle ) );
    if ( !player || !player->IsFakeClient() || !player->IsConnected() || !player->edict() || !cvar || !*cvar || !value ) return;
    if ( V_strlen(cvar) > 63 || V_strlen(value) > 255 ) return;
    ConVarRef ref(cvar);
    if ( ref.IsValid() && !ref.IsFlagSet( FCVAR_USERINFO ) ) return;
    engine->SetFakeClientConVarValue( player->edict(), cvar, value );
}

static void ScriptTLS_ScreenShake( const Vector &center, float amplitude, float frequency, float duration, float radius, int command, bool airShake )
{
    if ( !center.IsValid() || !IsFinite(amplitude) || !IsFinite(frequency) || !IsFinite(duration) || !IsFinite(radius) || command < SHAKE_START || command > SHAKE_START_NORUMBLE || amplitude < 0 || frequency < 0 || duration < 0 || radius < 0 ) return;
    UTIL_ScreenShake( center, amplitude, frequency, duration, radius, (ShakeCommand_t)command, airShake );
}

static void ScriptTLS_ScreenFade( HSCRIPT hPlayer, int red, int green, int blue, int alpha, float fadeTime, float fadeHold, int flags )
{
    if ( !IsFinite(fadeTime) || !IsFinite(fadeHold) || fadeTime < 0 || fadeHold < 0 ) return;
    color32 color = { (byte)clamp(red,0,255), (byte)clamp(green,0,255), (byte)clamp(blue,0,255), (byte)clamp(alpha,0,255) };
    if ( !IsValid(hPlayer) ) { UTIL_ScreenFadeAll( color, fadeTime, fadeHold, flags ); return; }
    CBasePlayer *player = ToBasePlayer( ToEnt(hPlayer) );
    if ( player && !player->IsMarkedForDeletion() ) UTIL_ScreenFade( player, color, fadeTime, fadeHold, flags );
}

static HSCRIPT ScriptTLS_GetListenServerHost(  )
{
    return engine->IsDedicatedServer() ? NULL : ToHScript( UTIL_GetListenServerHost() );
}


static HSCRIPT ScriptRetail_FindRescueAreaTrigger()
{
    if ( !TheDirector || !TheDirector->GetChallengeMode() || !TheTerrorNavMesh() ) return NULL;
    return ToHScript( TheDirector->GetChallengeMode()->FindRescueAreaTrigger() );
}
static int ScriptRetail_GetDifficulty() { return (int)GetDifficulty(); }
static const char *ScriptRetail_GetDifficultyString() { return GetDifficultyString( GetDifficulty() ); }
static bool ScriptRetail_HasConfigurableDifficultySetting() { return CTerrorGameRules::HasConfigurableDifficultySetting(); }
static bool ScriptRetail_IsMissionFinalMap() { return CTerrorGameRules::IsMissionFinalMap(); }
static int ScriptRetail_GetScavengeItemsGoal() { return TerrorGameRules() ? TerrorGameRules()->GetScavengeItemsGoal() : 0; }
static int ScriptRetail_GetScavengeItemsRemaining() { return TerrorGameRules() ? TerrorGameRules()->GetScavengeItemsRemaining() : 0; }
static void ScriptRetail_SetScavengeItemsGoal( int count )
{
    if ( TerrorGameRules() && count >= 0 ) TerrorGameRules()->SetScavengeItemsGoal( count );
}
static void ScriptRetail_SetScavengeItemsRemaining( int count )
{
    if ( !TerrorGameRules() || count < 0 ) return;
    TerrorGameRules()->SetScavengeItemsRemaining( count );
    if ( TheDirector ) TheDirector->SetScriptScavengeItemsRemaining( count );
}


// December 2020 retail global API.
static void ScriptRetail_LocalTime( HSCRIPT table )
{
    if ( !g_pScriptVM || !IsValid(table) || !g_pScriptVM->IsTable(table) ) return;
    struct tm now = {};
    Plat_ConvertToLocalTime( Plat_GetTime(), &now );
    g_pScriptVM->SetValue(table, "second", now.tm_sec);
    g_pScriptVM->SetValue(table, "minute", now.tm_min);
    g_pScriptVM->SetValue(table, "hour", now.tm_hour);
    g_pScriptVM->SetValue(table, "day", now.tm_mday);
    g_pScriptVM->SetValue(table, "month", now.tm_mon + 1);
    g_pScriptVM->SetValue(table, "year", now.tm_year + 1900);
    g_pScriptVM->SetValue(table, "dayofweek", now.tm_wday);
    g_pScriptVM->SetValue(table, "dayofyear", now.tm_yday);
    g_pScriptVM->SetValue(table, "daylightsavings", now.tm_isdst);
}
static void ScriptRetail_QueueSpeak( HSCRIPT actor, const char *conceptName, float delay, const char *modifiers )
{
    CBaseEntity *entity = ToEnt(actor);
    if ( !entity || entity->IsMarkedForDeletion() || !conceptName || !*conceptName ||
         !IsFinite(delay) || delay < 0.0f || !g_ResponseQueueManager.GetQueue() ) return;
    AI_CriteriaSet criteria;
    if ( modifiers && *modifiers ) criteria.Merge(modifiers);
    QueueSpeak( conceptName, EHANDLE(entity), delay, criteria );
}
static void ScriptRetail_RushVictim( HSCRIPT victim, float range )
{
    CTerrorPlayer *player = ToTerrorPlayer(ToEnt(victim));
    if ( !player || !player->IsAlive() || player->IsMarkedForDeletion() || !IsFinite(range) || range < 0.0f ) return;
    extern ConVar ZombieNoticeItRange;
    const float radius = range == 0.0f ? ZombieNoticeItRange.GetFloat() : range;
    // The older native RushVictim also commands special-infected bots.
    // The script contract specifically targets common/uncommon infected.
    auto rush = [player, radius](INextBot *bot) -> bool
    {
        CBaseCombatCharacter *entity = bot ? bot->GetEntity() : NULL;
        if ( entity && entity->IsAlive() && !entity->IsMarkedForDeletion() &&
             entity->MyInfectedPointer() &&
             (bot->GetPosition() - player->GetAbsOrigin()).IsLengthLessThan(radius) )
            bot->OnCommandAttack(player);
        return true;
    };
    TheNextBots().ForEachBot(rush);
}
static void ScriptRetail_ForceVersusStart()
{
    if ( TheDirector && TerrorGameRules() && CTerrorGameRules::IsVersusMode() )
        TheDirector->GetVersusMode()->ForceVersusStart();
}
static void ScriptRetail_ForceSurvivalStart()
{
    if ( TheDirector && TerrorGameRules() && CTerrorGameRules::IsSurvivalMode() &&
         !TheDirector->GetSurvivalMode()->IsSurvivalRoundActive() )
        TheDirector->GetSurvivalMode()->OnSurvivalRoundStarted(CDirectorSurvivalMode::SURVIVAL_TRIGGER_BATTLEFIELD);
}
static void ScriptRetail_ForceScavengeStart()
{
    if ( !TheDirector || !TerrorGameRules() || !CTerrorGameRules::IsScavengeMode() ||
         TheDirector->GetScavengeMode()->IsScavengeRoundActive() ) return;
    TheDirector->GetScavengeMode()->OnEndRoundSetupTime();
    TheDirector->GetScavengeMode()->OnScavengeRoundStarted();
}

extern void SendProxy_StringT_To_String( const SendProp *, const void *, const void *, DVariant *, int, int );
extern void *SendProxy_TerrorGameRules( const SendProp *, const void *, const void *, CSendProxyRecipients *, int );

namespace
{
enum TerrorNetPropType
{
	NETPROP_INVALID = -1,
	NETPROP_INT = 0, NETPROP_FLOAT, NETPROP_VECTOR, NETPROP_VECTOR_XY, NETPROP_STRING,
	NETPROP_ARRAY, NETPROP_TABLE, NETPROP_INT64, NETPROP_POOLED_STRING, NETPROP_BOOL,
	NETPROP_HANDLE, NETPROP_ENTITY
};

struct TerrorNetProp
{
	uint8 *address = NULL;
	TerrorNetPropType type = NETPROP_INVALID;
	TerrorNetPropType containerType = NETPROP_INVALID;
	int bytes = 0;
	int bits = 0;
	int count = 0;
	int elements = 0;
	int offset = 0;
	int flags = 0;
	bool networked = false;
	bool unsignedValue = false;

	template <typename T> T Read() const
	{
		T result;
		memcpy( &result, address, sizeof( T ) );
		return result;
	}

	template <typename T> void Write( const T &value ) const
	{
		memcpy( address, &value, sizeof( T ) );
	}
};

bool NetPropNameMatches( const char *name, const char *path, size_t length )
{
	return name && strlen( name ) == length && !strncmp( name, path, length );
}

SendProp *FindTerrorSendProp( SendTable *table, const char *path, size_t length, int depth )
{
	if ( !table || depth == 32 )
		return NULL;
	for ( int i = 0; i < table->GetNumProps(); ++i )
	{
		SendProp *prop = table->GetProp( i );
		if ( !prop->IsExcludeProp() && !prop->IsInsideArray() && NetPropNameMatches( prop->GetName(), path, length ) )
			return prop;
	}
	for ( int i = 0; i < table->GetNumProps(); ++i )
	{
		SendProp *prop = table->GetProp( i );
		// Zero-offset inline tables include inherited send tables and split tables.
		if ( prop->GetType() == DPT_DataTable && prop->GetOffset() == 0 &&
		     prop->GetDataTableProxyFn() == SendProxy_DataTableToDataTable )
		{
			if ( SendProp *found = FindTerrorSendProp( prop->GetDataTable(), path, length, depth + 1 ) )
				return found;
		}
	}
	return NULL;
}

typedescription_t *FindTerrorDataField( datamap_t *map, const char *path, size_t length )
{
	for ( ; map; map = map->baseMap )
	{
		for ( int i = 0; i < map->dataNumFields; ++i )
		{
			typedescription_t &field = map->dataDesc[i];
			if ( !( field.flags & ( FTYPEDESC_INPUT | FTYPEDESC_OUTPUT | FTYPEDESC_FUNCTIONTABLE ) ) &&
			     NetPropNameMatches( field.fieldName, path, length ) )
				return &field;
		}
	}
	return NULL;
}

TerrorNetProp DescribeTerrorDataField( CBaseEntity *entity, const char *path, int element )
{
	TerrorNetProp result;
	datamap_t *map = entity->GetDataDescMap();
	for ( ;; )
	{
		const char *dot = strchr( path, '.' );
		typedescription_t *field = FindTerrorDataField( map, path, strlen( path ) );
		if ( !field && dot )
		{
			field = FindTerrorDataField( map, path, dot - path );
			if ( !field || !field->td || ( field->flags & FTYPEDESC_PTR ) )
				return TerrorNetProp();
			result.offset += field->fieldOffset;
			map = field->td;
			path = dot + 1;
			continue;
		}
		if ( !field || element >= field->fieldSize || ( field->flags & FTYPEDESC_PTR ) )
			return TerrorNetProp();

		result.offset += field->fieldOffset;
		result.count = result.elements = field->fieldSize;
		result.flags = field->flags;
		switch ( field->fieldType )
		{
		case FIELD_TICK:
		case FIELD_MODELINDEX:
		case FIELD_MATERIALINDEX:
		case FIELD_INTEGER:
		case FIELD_COLOR32: result.type = NETPROP_INT; result.bytes = sizeof( int ); break;
		case FIELD_SHORT: result.type = NETPROP_INT; result.bytes = sizeof( int16 ); break;
		case FIELD_BOOLEAN: result.type = NETPROP_BOOL; result.bytes = sizeof( bool ); break;
		case FIELD_CHARACTER:
			result.type = field->fieldSize > 1 ? NETPROP_STRING : NETPROP_INT;
			result.bytes = result.type == NETPROP_STRING ? field->fieldSize : 1;
			if ( result.type == NETPROP_STRING && element != 0 )
				return TerrorNetProp();
			break;
		case FIELD_INTEGER64: result.type = NETPROP_INT64; result.bytes = sizeof( int64 ); break;
		case FIELD_FLOAT:
		case FIELD_TIME: result.type = NETPROP_FLOAT; result.bytes = sizeof( float ); break;
		case FIELD_VECTOR:
		case FIELD_POSITION_VECTOR: result.type = NETPROP_VECTOR; result.bytes = sizeof( Vector ); break;
		case FIELD_VECTOR2D: result.type = NETPROP_VECTOR_XY; result.bytes = sizeof( Vector2D ); break;
		case FIELD_MODELNAME:
		case FIELD_SOUNDNAME:
		case FIELD_STRING: result.type = NETPROP_POOLED_STRING; result.bytes = sizeof( string_t ); break;
		case FIELD_EHANDLE: result.type = NETPROP_HANDLE; result.bytes = sizeof( EHANDLE ); break;
		case FIELD_CLASSPTR: result.type = NETPROP_ENTITY; result.bytes = sizeof( CBaseEntity * ); break;
		default: return TerrorNetProp();
		}

		// Datamap metadata records the real backing size in this branch.
		// Reject mismatches before reading or writing an array element.
		const int expectedSize = result.type == NETPROP_STRING ? result.bytes : result.bytes * result.elements;
		if ( field->fieldSizeInBytes != expectedSize )
			return TerrorNetProp();
		result.offset += element * result.bytes;
		result.address = reinterpret_cast<uint8 *>( entity ) + result.offset;
		result.bits = result.type == NETPROP_BOOL ? 1 : result.bytes * 8;
		return result;
	}
}

TerrorNetProp DescribeTerrorSendProp( CBaseEntity *entity, const char *path, int element )
{
	const char *const originalPath = path;
	TerrorNetProp result;
	ServerClass *serverClass = entity->GetServerClass();
	SendTable *table = serverClass ? serverClass->m_pTable : NULL;
	uint8 *base = reinterpret_cast<uint8 *>( entity );
	SendProp *prop = NULL;
	for ( ;; )
	{
		const char *dot = strchr( path, '.' );
		prop = FindTerrorSendProp( table, path, strlen( path ), 0 );
		if ( prop )
			break;
		// The rules proxy has its own backing object. Stock scripts can use
		// either a qualified name or an unqualified game rules property.
		if ( base == reinterpret_cast<uint8 *>( entity ) && dynamic_cast<CTerrorGameRulesProxy *>( entity ) &&
		     ( !dot || !FindTerrorSendProp( table, path, dot - path, 0 ) ) )
		{
			SendProp *rules = FindTerrorSendProp( table, "terror_gamerules_data", sizeof( "terror_gamerules_data" ) - 1, 0 );
			if ( rules && rules->GetDataTableProxyFn() == SendProxy_TerrorGameRules )
			{
				base = reinterpret_cast<uint8 *>( TerrorGameRules() );
				if ( !base )
					return TerrorNetProp();
				table = rules->GetDataTable();
				continue;
			}
		}
		if ( !dot )
			return result;

		prop = FindTerrorSendProp( table, path, dot - path, 0 );
		if ( !prop || prop->GetType() != DPT_DataTable )
			return result;
		SendTableProxyFn proxy = prop->GetDataTableProxyFn();
		if ( proxy == SendProxy_TerrorGameRules )
		{
			base = reinterpret_cast<uint8 *>( TerrorGameRules() );
			result.offset = 0;
			if ( !base )
				return TerrorNetProp();
		}
		else if ( proxy == SendProxy_DataTableToDataTable )
			result.offset += prop->GetOffset();
		else
			return TerrorNetProp();
		table = prop->GetDataTable();
		path = dot + 1;
	}

	result.offset += prop->GetOffset();
	result.elements = prop->GetNumElements();
	if ( prop->GetType() == DPT_Array )
	{
		// Native GetPropType classifies the property, not its selected element.
		result.containerType = NETPROP_ARRAY;
		result.count = result.elements;
		if ( element >= result.count )
			return TerrorNetProp();
		result.offset += element * prop->GetElementStride();
		prop = prop->GetArrayProp();
		if ( !prop )
			return TerrorNetProp();
		result.offset += prop->GetOffset();
	}
	else if ( prop->GetType() == DPT_DataTable )
	{
		result.containerType = NETPROP_TABLE;
		SendTable *children = prop->GetDataTable();
		if ( !children || element >= children->GetNumProps() ||
		     prop->GetDataTableProxyFn() != SendProxy_DataTableToDataTable )
			return TerrorNetProp();
		result.count = children->GetNumProps();
		prop = children->GetProp( element );
		result.offset += prop->GetOffset();
	}
	else if ( element != 0 )
		return TerrorNetProp();

	result.flags = prop->GetFlags();
	result.bits = prop->m_nBits;
	const SendVarProxyFn proxy = prop->GetProxyFn();
	const CStandardSendProxies &standard = g_StandardSendProxies;
	switch ( prop->GetType() )
	{
	case DPT_Int:
		// Send precision is independent of the size of the actual C++ field.
		if ( proxy == SendProxy_EHandleToInt )
		{
			result.type = NETPROP_HANDLE;
			result.bytes = sizeof( EHANDLE );
			break;
		}
		if ( proxy == standard.m_Int8ToInt32 || proxy == standard.m_UInt8ToInt32 )
			result.bytes = 1;
		else if ( proxy == standard.m_Int16ToInt32 || proxy == standard.m_UInt16ToInt32 ||
		          proxy == SendProxy_ShortAddOne )
			result.bytes = 2;
		else if ( proxy == standard.m_Int32ToInt32 || proxy == standard.m_UInt32ToInt32 ||
		          proxy == SendProxy_Color32ToInt32 || proxy == SendProxy_IntAddOne )
			result.bytes = 4;
		else
		{
			// Custom integer proxies can read a byte or short even when their
			// network precision differs. A matching datamap establishes storage
			// width while retaining this send property's change notification.
			const TerrorNetProp field = DescribeTerrorDataField( entity, originalPath, element );
			if ( field.address != base + result.offset ||
			     ( field.type != NETPROP_INT && field.type != NETPROP_BOOL ) )
				return TerrorNetProp();
			result.bytes = field.bytes;
		}
		result.unsignedValue = ( result.flags & SPROP_UNSIGNED ) != 0;
		result.type = result.bits == 1 && result.bytes == sizeof( bool ) ? NETPROP_BOOL : NETPROP_INT;
		break;
	case DPT_Int64: result.type = NETPROP_INT64; result.bytes = sizeof( int64 ); break;
	case DPT_Float: result.type = NETPROP_FLOAT; result.bytes = sizeof( float ); break;
	case DPT_Vector: result.type = NETPROP_VECTOR; result.bytes = sizeof( Vector ); break;
	case DPT_VectorXY: result.type = NETPROP_VECTOR_XY; result.bytes = sizeof( Vector2D ); break;
	case DPT_String:
		if ( proxy == SendProxy_StringT_To_String )
		{
			result.type = NETPROP_POOLED_STRING;
			result.bytes = sizeof( string_t );
		}
		else if ( proxy == SendProxy_StringToString )
			result.type = NETPROP_STRING;
		else
			return TerrorNetProp();
		break;
	default: return TerrorNetProp();
	}

	result.address = base + result.offset;
	result.networked = true;
	return result;
}

TerrorNetProp FindTerrorNetProp( CBaseEntity *entity, const char *path, int element )
{
	if ( !entity || !path || !*path || element < 0 )
		return TerrorNetProp();
	if ( V_stristr( path, "EntityQuality" ) || V_stristr( path, "AccountID" ) )
		return TerrorNetProp();
	const bool sendTableOnly = !strncmp( path, "SendTable.", 10 );
	if ( sendTableOnly )
		path += 10;
	if ( !strncmp( path, "DataMap.", 8 ) )
		return DescribeTerrorDataField( entity, path + 8, element );

	TerrorNetProp result = DescribeTerrorSendProp( entity, path, element );
	if ( !result.address )
		return sendTableOnly ? result : DescribeTerrorDataField( entity, path, element );
	if ( result.type == NETPROP_STRING )
	{
		// SendPropString does not retain the backing character buffer capacity.
		const TerrorNetProp field = DescribeTerrorDataField( entity, path, element );
		if ( field.type == NETPROP_STRING && field.address == result.address )
			result.bytes = field.bytes;
	}
	return result;
}

void NotifyTerrorNetPropWrite( CBaseEntity *entity, const TerrorNetProp &prop )
{
	if ( prop.networked )
	{
		if ( prop.address == reinterpret_cast<uint8 *>( entity ) + prop.offset )
			entity->NetworkStateChanged( prop.address );
		else
			entity->NetworkStateChanged();
	}
}
}

class CTerrorScriptNetProps
{
public:
	int GetPropInt( HSCRIPT entity, const char *path ) { return GetPropIntArray( entity, path, 0 ); }
	float GetPropFloat( HSCRIPT entity, const char *path ) { return GetPropFloatArray( entity, path, 0 ); }
	Vector GetPropVector( HSCRIPT entity, const char *path ) { return GetPropVectorArray( entity, path, 0 ); }
	HSCRIPT GetPropEntity( HSCRIPT entity, const char *path ) { return GetPropEntityArray( entity, path, 0 ); }
	const char *GetPropString( HSCRIPT entity, const char *path ) { return GetPropStringArray( entity, path, 0 ); }
	bool GetPropBool( HSCRIPT entity, const char *path ) { return GetPropBoolArray( entity, path, 0 ); }

	void SetPropInt( HSCRIPT entity, const char *path, int value ) { SetPropIntArray( entity, path, value, 0 ); }
	void SetPropFloat( HSCRIPT entity, const char *path, float value ) { SetPropFloatArray( entity, path, value, 0 ); }
	void SetPropVector( HSCRIPT entity, const char *path, const Vector &value ) { SetPropVectorArray( entity, path, value, 0 ); }
	void SetPropEntity( HSCRIPT entity, const char *path, HSCRIPT value ) { SetPropEntityArray( entity, path, value, 0 ); }
	void SetPropString( HSCRIPT entity, const char *path, const char *value ) { SetPropStringArray( entity, path, value, 0 ); }
	void SetPropBool( HSCRIPT entity, const char *path, bool value ) { SetPropBoolArray( entity, path, value, 0 ); }

	int GetPropIntArray( HSCRIPT entity, const char *path, int element )
	{
		const TerrorNetProp prop = FindTerrorNetProp( ToEnt( entity ), path, element );
		switch ( prop.type )
		{
		case NETPROP_HANDLE: return prop.Read<EHANDLE>().ToInt();
		case NETPROP_BOOL: return prop.Read<uint8>() != 0;
		case NETPROP_INT:
			if ( prop.bytes == 1 )
				return prop.unsignedValue ? static_cast<int>( prop.Read<uint8>() ) : prop.Read<int8>();
			if ( prop.bytes == 2 )
				return prop.unsignedValue ? static_cast<int>( prop.Read<uint16>() ) : prop.Read<int16>();
			return prop.Read<int32>();
		default: return -1;
		}
	}
	float GetPropFloatArray( HSCRIPT entity, const char *path, int element )
	{
		const TerrorNetProp prop = FindTerrorNetProp( ToEnt( entity ), path, element );
		return prop.type == NETPROP_FLOAT ? prop.Read<float>() : -1.0f;
	}
	Vector GetPropVectorArray( HSCRIPT entity, const char *path, int element )
	{
		const TerrorNetProp prop = FindTerrorNetProp( ToEnt( entity ), path, element );
		if ( prop.type == NETPROP_VECTOR )
			return prop.Read<Vector>();
		if ( prop.type == NETPROP_VECTOR_XY )
		{
			const Vector2D value = prop.Read<Vector2D>();
			return Vector( value.x, value.y, 0 );
		}
		return vec3_origin;
	}
	HSCRIPT GetPropEntityArray( HSCRIPT entity, const char *path, int element )
	{
		const TerrorNetProp prop = FindTerrorNetProp( ToEnt( entity ), path, element );
		if ( prop.type == NETPROP_HANDLE )
			return ToHScript( prop.Read<EHANDLE>().Get() );
		if ( prop.type == NETPROP_ENTITY )
			return ToHScript( prop.Read<CBaseEntity *>() );
		return NULL;
	}
	const char *GetPropStringArray( HSCRIPT entity, const char *path, int element )
	{
		const TerrorNetProp prop = FindTerrorNetProp( ToEnt( entity ), path, element );
		if ( prop.type == NETPROP_POOLED_STRING )
		{
			const string_t value = prop.Read<string_t>();
			return value != NULL_STRING ? STRING( value ) : "";
		}
		if ( prop.type == NETPROP_STRING && ( prop.bytes > 0 && memchr( prop.address, '\0', prop.bytes ) ) )
			return reinterpret_cast<const char *>( prop.address );
		return "";
	}
	bool GetPropBoolArray( HSCRIPT entity, const char *path, int element )
	{
		const TerrorNetProp prop = FindTerrorNetProp( ToEnt( entity ), path, element );
		return prop.type == NETPROP_BOOL && prop.Read<uint8>() != 0;
	}

	void SetPropIntArray( HSCRIPT handle, const char *path, int value, int element )
	{
		CBaseEntity *entity = ToEnt( handle );
		const TerrorNetProp prop = FindTerrorNetProp( entity, path, element );
		if ( prop.type == NETPROP_BOOL )
			prop.Write( static_cast<uint8>( value != 0 ) );
		else if ( prop.type == NETPROP_HANDLE )
		{
			const CBaseHandle target = CBaseHandle::UnsafeFromIndex( value );
			if ( target.IsValid() && !target.Get() )
				return;
			prop.Write( target );
		}
		else if ( prop.type == NETPROP_INT )
		{
			if ( prop.bytes == 1 )
				prop.Write( static_cast<uint8>( value ) );
			else if ( prop.bytes == 2 )
				prop.Write( static_cast<uint16>( value ) );
			else
				prop.Write( static_cast<int32>( value ) );
		}
		else
			return;
		NotifyTerrorNetPropWrite( entity, prop );
	}
	void SetPropFloatArray( HSCRIPT handle, const char *path, float value, int element )
	{
		CBaseEntity *entity = ToEnt( handle );
		const TerrorNetProp prop = FindTerrorNetProp( entity, path, element );
		if ( prop.type != NETPROP_FLOAT || !IsFinite( value ) )
			return;
		prop.Write( value );
		NotifyTerrorNetPropWrite( entity, prop );
	}
	void SetPropVectorArray( HSCRIPT handle, const char *path, const Vector &value, int element )
	{
		CBaseEntity *entity = ToEnt( handle );
		const TerrorNetProp prop = FindTerrorNetProp( entity, path, element );
		if ( !value.IsValid() )
			return;
		if ( prop.type == NETPROP_VECTOR )
			prop.Write( value );
		else if ( prop.type == NETPROP_VECTOR_XY )
			prop.Write( Vector2D( value.x, value.y ) );
		else
			return;
		NotifyTerrorNetPropWrite( entity, prop );
	}
	void SetPropEntityArray( HSCRIPT handle, const char *path, HSCRIPT value, int element )
	{
		CBaseEntity *entity = ToEnt( handle );
		const TerrorNetProp prop = FindTerrorNetProp( entity, path, element );
		CBaseEntity *target = ToEnt( value );
		if ( prop.type == NETPROP_HANDLE )
			prop.Write( EHANDLE( target ) );
		else if ( prop.type == NETPROP_ENTITY )
			prop.Write( target );
		else
			return;
		NotifyTerrorNetPropWrite( entity, prop );
	}
	void SetPropStringArray( HSCRIPT handle, const char *path, const char *value, int element )
	{
		CBaseEntity *entity = ToEnt( handle );
		const TerrorNetProp prop = FindTerrorNetProp( entity, path, element );
		if ( !value )
			return;
		if ( prop.type == NETPROP_POOLED_STRING )
			prop.Write( AllocPooledString( value ) );
		else if ( prop.type == NETPROP_STRING && prop.bytes > 0 )
			V_strncpy( reinterpret_cast<char *>( prop.address ), value, prop.bytes );
		else
			return;
		NotifyTerrorNetPropWrite( entity, prop );
	}
	void SetPropBoolArray( HSCRIPT handle, const char *path, bool value, int element )
	{
		CBaseEntity *entity = ToEnt( handle );
		const TerrorNetProp prop = FindTerrorNetProp( entity, path, element );
		if ( prop.type != NETPROP_BOOL )
			return;
		prop.Write( static_cast<uint8>( value ) );
		NotifyTerrorNetPropWrite( entity, prop );
	}

	bool HasProp( HSCRIPT entity, const char *path )
	{
		return FindTerrorNetProp( ToEnt( entity ), path, 0 ).address != NULL;
	}
	int GetPropArraySize( HSCRIPT entity, const char *path )
	{
		const TerrorNetProp prop = FindTerrorNetProp( ToEnt( entity ), path, 0 );
		return prop.address ? prop.count : -1;
	}
	const char *GetPropType( HSCRIPT entity, const char *path )
	{
		const TerrorNetProp prop = FindTerrorNetProp( ToEnt( entity ), path, 0 );
		// L4D2 GetPropType reports DPT_Array and DPT_DataTable as containers.
		const TerrorNetPropType type = prop.containerType != NETPROP_INVALID ? prop.containerType : prop.type;
		switch ( type )
		{
		case NETPROP_INT:
		case NETPROP_BOOL:
		case NETPROP_HANDLE: return "integer";
		case NETPROP_INT64: return "integer64";
		case NETPROP_FLOAT: return "float";
		case NETPROP_VECTOR: return "Vector";
		case NETPROP_VECTOR_XY: return "VectorXY";
		case NETPROP_ARRAY: return "array";
		case NETPROP_TABLE: return "table";
		case NETPROP_STRING:
		case NETPROP_POOLED_STRING: return "string";
		case NETPROP_ENTITY: return "instance";
		default: return NULL;
		}
	}
	bool GetPropInfo( HSCRIPT entity, const char *path, int element, HSCRIPT table )
	{
		if ( !g_pScriptVM || !table || table == INVALID_HSCRIPT )
			return false;
		const TerrorNetProp prop = FindTerrorNetProp( ToEnt( entity ), path, element );
		if ( !prop.address )
			return false;
		g_pScriptVM->SetValue( table, "is_sendprop", prop.networked );
		g_pScriptVM->SetValue( table, "type", static_cast<int>( prop.type ) );
		g_pScriptVM->SetValue( table, "bits", prop.bits );
		g_pScriptVM->SetValue( table, "elements", prop.elements );
		g_pScriptVM->SetValue( table, "offset", prop.offset );
		g_pScriptVM->SetValue( table, "length", prop.type == NETPROP_STRING && prop.bytes > 0 ? prop.bytes : 1 );
		g_pScriptVM->SetValue( table, "array_props", prop.count );
		g_pScriptVM->SetValue( table, "flags", prop.flags );
		return true;
	}
};
BEGIN_SCRIPTDESC_ROOT_NAMED( CTerrorScriptNetProps, "CNetPropManager", SCRIPT_SINGLETON "Read or write entity properties." )
	DEFINE_SCRIPTFUNC( GetPropInt, "Read int property." )
	DEFINE_SCRIPTFUNC( GetPropIntArray, "Read int array element." )
	DEFINE_SCRIPTFUNC( SetPropInt, "Write int property." )
	DEFINE_SCRIPTFUNC( SetPropIntArray, "Write int array element." )
	DEFINE_SCRIPTFUNC( GetPropFloat, "Read float property." )
	DEFINE_SCRIPTFUNC( GetPropFloatArray, "Read float array element." )
	DEFINE_SCRIPTFUNC( SetPropFloat, "Write float property." )
	DEFINE_SCRIPTFUNC( SetPropFloatArray, "Write float array element." )
	DEFINE_SCRIPTFUNC( GetPropVector, "Read vector property." )
	DEFINE_SCRIPTFUNC( GetPropVectorArray, "Read vector array element." )
	DEFINE_SCRIPTFUNC( SetPropVector, "Write vector property." )
	DEFINE_SCRIPTFUNC( SetPropVectorArray, "Write vector array element." )
	DEFINE_SCRIPTFUNC( GetPropEntity, "Read entity property." )
	DEFINE_SCRIPTFUNC( GetPropEntityArray, "Read entity array element." )
	DEFINE_SCRIPTFUNC( SetPropEntity, "Write entity property." )
	DEFINE_SCRIPTFUNC( SetPropEntityArray, "Write entity array element." )
	DEFINE_SCRIPTFUNC( GetPropString, "Read string property." )
	DEFINE_SCRIPTFUNC( GetPropStringArray, "Read string array element." )
	DEFINE_SCRIPTFUNC( SetPropString, "Write string property." )
	DEFINE_SCRIPTFUNC( SetPropStringArray, "Write string array element." )
	DEFINE_SCRIPTFUNC( GetPropBool, "Read bool property." )
	DEFINE_SCRIPTFUNC( GetPropBoolArray, "Read bool array element." )
	DEFINE_SCRIPTFUNC( SetPropBool, "Write bool property." )
	DEFINE_SCRIPTFUNC( SetPropBoolArray, "Write bool array element." )
	DEFINE_SCRIPTFUNC( HasProp, "Check whether an entity has a property." )
	DEFINE_SCRIPTFUNC( GetPropArraySize, "Get the number of elements in an entity property." )
	DEFINE_SCRIPTFUNC( GetPropType, "Get the type of an entity property." )
	DEFINE_SCRIPTFUNC( GetPropInfo, "Fill a table with metadata for an entity property." )
END_SCRIPTDESC()
static CTerrorScriptNetProps s_TerrorScriptNetProps;

class CTerrorScriptEntityOutputs
{
	CBaseEntityOutput *Find( HSCRIPT handle, const char *name )
	{
		CBaseEntity *entity = ToEnt( handle );
		return entity && name ? entity->FindNamedOutput( name ) : NULL;
	}
public:
	int GetNumElements( HSCRIPT entity, const char *name )
	{
		CBaseEntityOutput *output = Find( entity, name );
		return output ? output->NumberOfElements() : -1;
	}
	bool HasOutput( HSCRIPT entity, const char *name ) { return Find( entity, name ) != NULL; }
	bool HasAction( HSCRIPT entity, const char *name )
	{
		CBaseEntityOutput *output = Find( entity, name );
		return output && output->GetFirstAction();
	}
	void GetOutputTable( HSCRIPT entity, const char *name, HSCRIPT table, int index )
	{
		CBaseEntityOutput *output = Find( entity, name );
		if ( !output || !g_pScriptVM || !table || table == INVALID_HSCRIPT || !g_pScriptVM->IsTable( table ) || index < 0 ) return;
		CEventAction *action = output->GetFirstAction();
		while ( action && index-- > 0 ) action = action->m_pNext;
		if ( !action ) return;
		g_pScriptVM->SetValue( table, "target", STRING( action->m_iTarget ) );
		g_pScriptVM->SetValue( table, "input", STRING( action->m_iTargetInput ) );
		g_pScriptVM->SetValue( table, "parameter", STRING( action->m_iParameter ) );
		g_pScriptVM->SetValue( table, "delay", action->m_flDelay );
		g_pScriptVM->SetValue( table, "times_to_fire", action->m_nTimesToFire );
	}
	void AddOutput( HSCRIPT entity, const char *name, const char *target,
	                const char *input, const char *parameter, float delay, int count )
	{
		CBaseEntityOutput *output = Find( entity, name );
		if ( !output || !IsFinite( delay ) ) return;
		CEventAction *action = new CEventAction;
		action->m_iTarget = AllocPooledString( target ? target : "" );
		action->m_iTargetInput = AllocPooledString( input ? input : "" );
		action->m_iParameter = AllocPooledString( parameter ? parameter : "" );
		action->m_flDelay = delay;
		action->m_nTimesToFire = count;
		output->AddEventAction( action );
	}
	void RemoveOutput( HSCRIPT entity, const char *name, const char *target,
	                   const char *input, const char *parameter )
	{
		CBaseEntityOutput *output = Find( entity, name );
		if ( !output ) return;
		if ( !target || !target[0] ) { output->DeleteAllElements(); return; }
		for ( CEventAction *action = output->GetFirstAction(); action; )
		{
			CEventAction *next = action->m_pNext;
			if ( AllocPooledString( target ) == action->m_iTarget &&
			     ( !input || !input[0] ||
			       ( AllocPooledString( input ) == action->m_iTargetInput &&
			         AllocPooledString( parameter ? parameter : "" ) == action->m_iParameter ) ) )
			{
				output->RemoveEventAction( action );
				delete action;
			}
			action = next;
		}
	}
};
BEGIN_SCRIPTDESC_ROOT_NAMED( CTerrorScriptEntityOutputs, "CScriptEntityOutputs", SCRIPT_SINGLETON "Read and edit entity output actions." )
	DEFINE_SCRIPTFUNC( GetNumElements, "Get an output's action count, or -1 if missing." )
	DEFINE_SCRIPTFUNC( GetOutputTable, "Read an indexed output action into a table." )
	DEFINE_SCRIPTFUNC( HasOutput, "Whether an output is declared on the entity." )
	DEFINE_SCRIPTFUNC( HasAction, "Whether an output has any connected actions." )
	DEFINE_SCRIPTFUNC( AddOutput, "Add a target/input/parameter/delay/count action." )
	DEFINE_SCRIPTFUNC( RemoveOutput, "Remove matching actions, or all with an empty target." )
END_SCRIPTDESC()
static CTerrorScriptEntityOutputs s_TerrorScriptEntityOutputs;

class CTerrorScriptResponseCriteria
{
public:
	const char *GetValue( HSCRIPT handle, const char *name )
	{
		m_value[0] = '\0';
		CBaseEntity *entity = ToEnt( handle );
		if ( !entity || !name ) return m_value;
		AI_CriteriaSet criteria;
		entity->ModifyOrAppendCriteria( criteria );
		const int index = criteria.FindCriterionIndex( name );
		if ( index >= 0 && index < criteria.GetCount() )
			V_strncpy( m_value, criteria.GetValue( index ), sizeof( m_value ) );
		return m_value;
	}
	bool HasCriterion( HSCRIPT handle, const char *name )
	{
		CBaseEntity *entity = ToEnt( handle );
		if ( !entity || !name ) return false;
		AI_CriteriaSet criteria;
		entity->ModifyOrAppendCriteria( criteria );
		const int index = criteria.FindCriterionIndex( name );
		return index >= 0 && index < criteria.GetCount();
	}
	void GetTable( HSCRIPT handle, HSCRIPT table )
	{
		CBaseEntity *entity = ToEnt( handle );
		if ( !entity || !g_pScriptVM || !table || table == INVALID_HSCRIPT || !g_pScriptVM->IsTable( table ) ) return;
		AI_CriteriaSet criteria;
		entity->ModifyOrAppendCriteria( criteria );
		for ( int i = 0; i < criteria.GetCount(); ++i )
			g_pScriptVM->SetValue( table, criteria.GetName( i ), criteria.GetValue( i ) );
	}
private:
	char m_value[64];
};
BEGIN_SCRIPTDESC_ROOT_NAMED( CTerrorScriptResponseCriteria, "CScriptResponseCriteria", SCRIPT_SINGLETON "Inspect an entity's response criteria." )
	DEFINE_SCRIPTFUNC( GetValue, "Read a response criterion, or an empty string." )
	DEFINE_SCRIPTFUNC( HasCriterion, "Whether an entity has a response criterion." )
	DEFINE_SCRIPTFUNC( GetTable, "Fill a table with all entity response criteria." )
END_SCRIPTDESC()
static CTerrorScriptResponseCriteria s_TerrorScriptResponseCriteria;

static bool TerrorHasPlayerControlledZombies()
{
	return TerrorGameRules() && TerrorGameRules()->HasPlayerControlledZombies();
}

static float ScriptFrameTime() { return gpGlobals->frametime; }
static float ScriptIntervalPerTick() { return gpGlobals->interval_per_tick; }
static int ScriptMaxPlayers() { return gpGlobals->maxClients; }
static bool ScriptIsDedicatedServer() { return engine->IsDedicatedServer(); }
static bool ScriptIsServer() { return true; }
static bool ScriptIsClient() { return false; }
static int ScriptGetDeveloperLevel() { return developer.GetInt(); }

static void DoEntFireByInstanceHandle( HSCRIPT hTarget, const char *action, const char *parameter, float delay, HSCRIPT hActivator, HSCRIPT hCaller )
{
    CBaseEntity *target = ToEnt( hTarget );
    if ( !target || target->IsMarkedForDeletion() || !IsFinite( delay ) ) return;
    // Preserve the multiplayer server-command restriction when firing by handle.
    if ( gpGlobals->maxClients > 1 && FClassnameIs( target, "point_servercommand" ) ) return;
    variant_t value;
    if ( parameter && *parameter ) value.SetString( AllocPooledString( parameter ) );
    g_EventQueue.AddEvent( target, action && *action ? action : "Use", value, MAX( 0.0f, delay ), ToEnt( hActivator ), ToEnt( hCaller ) );
}

static void ScriptDispatchParticleEffect( const char *pszParticleName, const Vector &vOrigin, const Vector &vAngle )
{
	if ( !pszParticleName || !*pszParticleName || !vOrigin.IsValid() || !vAngle.IsValid() )
		return;
	if ( !g_pStringTableParticleEffectNames || GetParticleSystemIndex( pszParticleName ) <= 0 )
		return;
	QAngle qAngle;
	VectorAngles( vAngle, qAngle );
	DispatchParticleEffect( pszParticleName, vOrigin, qAngle );
}

static void ScriptPrecacheParticleSystem( const char *name )
{
	if ( !name || !*name || V_strlen( name ) >= MAX_PATH || !g_pStringTableParticleEffectNames ) return;
	if ( g_pStringTableParticleEffectNames->FindStringIndex( name ) != INVALID_STRING_INDEX ) return;
	if ( g_pStringTableParticleEffectNames->GetNumStrings() < g_pStringTableParticleEffectNames->GetMaxStrings() ) PrecacheParticleSystem( name );
}

static const char *Script_GetCurrentMapName()
{
	return STRING( gpGlobals->mapname );
}
#endif

void RegisterScriptGameEventListener( const char* pszEventName )
{
	g_VScriptGameEventListener.ListenForGameEvent( pszEventName );
}

void CollectGameEventCallbacksInScope( HSCRIPT scope )
{
	g_VScriptGameEventListener.CollectGameEventCallbacksInScope( scope );
}

void ClearScriptGameEventListeners( void )
{
	g_VScriptGameEventListener.StopListeningForAllEvents();
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
static float Time()
{
	return gpGlobals->curtime;
}

static void SendToConsole( const char *pszCommand )
{
	CBasePlayer *pPlayer = UTIL_GetLocalPlayerOrListenServerHost();
	if ( !pPlayer )
	{
		DevMsg ("Cannot execute \"%s\", no player\n", pszCommand );
		return;
	}

	engine->ClientCommand( pPlayer->edict(), "%s", pszCommand );
}

static void SendToServerConsole( const char *pszCommand )
{
	engine->ServerCommand( UTIL_VarArgs( "%s\n", pszCommand ) );
}

static const char *DoUniqueString( const char *pszBase )
{
	static char szBuf[512];
	g_pScriptVM->GenerateUniqueKey( pszBase, szBuf, ARRAYSIZE(szBuf) );
	return szBuf;
}

static void DoEntFire( const char *pszTarget, const char *pszAction, const char *pszValue, float delay, HSCRIPT hActivator, HSCRIPT hCaller )
{
	const char *target = "", *action = "Use";
	variant_t value;

	target = STRING( AllocPooledString( pszTarget ) );

	// Don't allow them to run anything on a point_servercommand unless they're the host player. Otherwise they can ent_fire
	// and run any command on the server. Admittedly, they can only do the ent_fire if sv_cheats is on, but 
	// people complained about users resetting the rcon password if the server briefly turned on cheats like this:
	//    give point_servercommand
	//    ent_fire point_servercommand command "rcon_password mynewpassword"
	if ( gpGlobals->maxClients > 1 && V_stricmp( target, "point_servercommand" ) == 0 )
	{
		return;
	}

	if ( *pszAction )
	{
		action = STRING( AllocPooledString( pszAction ) );
	}
	if ( *pszValue )
	{
		value.SetString( AllocPooledString( pszValue ) );
	}
	if ( delay < 0 )
	{
		delay = 0;
	}

	g_EventQueue.AddEvent( target, action, value, delay, ToEnt(hActivator), ToEnt(hCaller) );
}

// filled in by RunScript, below - hack for now to avoid having to add a &bool passthrough all the way in/out of the ScriptVM
static bool g_ScriptLastCompileScriptMissing = false;

bool DoIncludeScript( const char *pszScript, HSCRIPT hScope )
{
	if ( !VScriptServerRunScript( pszScript, hScope, true ) )
	{
		if (!g_ScriptLastCompileScriptMissing)   // only raise exception if we found a script and failed to compile, not if just a missing/empty file
			g_pScriptVM->RaiseException( CFmtStr( "Failed to include script \"%s\"", ( pszScript ) ? pszScript : "unknown" ) );
		else
			DevMsg( "IncludeScript Warning - Script %s either missing or empty\n", ( pszScript ) ? pszScript : "unknown" );
		return false;
	}
	return true;
}

// Some game events pass entity's by their entindex. This lets scripts translate that
// into a handle to the entity's script instance.
HSCRIPT EntIndexToHScript( int entityIndex )
{
	return ToHScript( UTIL_EntityByIndex( entityIndex ) );
}

HSCRIPT PlayerInstanceFromIndex( int idx )
{
	return ToHScript( UTIL_PlayerByIndex( idx ) );
}

// Fires a game event from a script file to any listening script hooks.
// NOTE: this only goes from script, to script. No C code game event listeners
// will be notified.
bool ScriptFireGameEvent( const char* szName, HSCRIPT params )
{
	if ( !szName )
		return false;

	g_VScriptGameEventListener.RunGameEventCallbacks( szName, params );
	return true;
}

const Vector &RotatePosition( const Vector rotateOrigin, const QAngle rotateAngles, const Vector position )
{
	VMatrix rotationMatrix;
	static Vector vecRotated;
	rotationMatrix.SetupMatrixOrgAngles( rotateOrigin, rotateAngles );
	vecRotated = rotationMatrix.ApplyRotation( position );
	return vecRotated;
}

QAngle RotateOrientation( QAngle posAngles, QAngle entAngles )
{
	matrix3x4_t posMat;
	AngleMatrix( posAngles, posMat );

	matrix3x4_t entMat;
	AngleMatrix( entAngles, entMat );

	matrix3x4_t outMat;
	ConcatTransforms( posMat, entMat, outMat );
	
	QAngle outAngles;
	MatrixAngles( outMat, outAngles );
	return outAngles;
}

//-----------------------------------------------------------------------------
// TERROR: preserve retail map-script keyvalues, including fractional values and repeated outputs.
static bool ParseSpawnTable( CBaseEntity *entity, HSCRIPT table, const char *overrideKey, int depth, int &budget )
{
    if ( !entity || !g_pScriptVM || !IsValid( table ) || !g_pScriptVM->IsTable( table ) || depth >= 16 ) return false;
    const int count = g_pScriptVM->GetNumTableEntries( table );
    if ( count < 0 || count > budget ) return false;
    int iter = 0;
    for ( int i = 0; i < count; ++i )
    {
        if ( --budget < 0 ) return false;
        ScriptVariant_t key, value;
        iter = g_pScriptVM->GetKeyValue( table, iter, &key, &value );
        if ( iter < 0 ) return false;
        const char *name = overrideKey ? overrideKey : (key.GetType() == FIELD_CSTRING ? (const char *)key : NULL);
        bool valid = true;
        if ( name && *name )
        {
            char number[64];
            switch ( value.GetType() )
            {
            case FIELD_VECTOR:
                if ( ((const Vector &)value).IsValid() ) entity->KeyValueFromVector( name, value );
                else valid = false;
                break;
            case FIELD_QANGLE:
                if ( ((const QAngle &)value).IsValid() )
                {
                    const QAngle &angle = value;
                    entity->KeyValueFromVector( name, Vector( angle.x, angle.y, angle.z ) );
                }
                else valid = false;
                break;
            case FIELD_INTEGER: case FIELD_SHORT: case FIELD_INTEGER64:
                V_snprintf( number, sizeof(number), "%lld", (long long)(int64)value );
                entity->KeyValueFromString( name, number );
                break;
            case FIELD_UINT: case FIELD_UINT64:
                V_snprintf( number, sizeof(number), "%llu", (unsigned long long)(uint64)value );
                entity->KeyValueFromString( name, number );
                break;
            case FIELD_FLOAT: case FIELD_FLOAT64:
                if ( IsFinite( (float)value ) )
                {
                    V_snprintf( number, sizeof(number), "%.9g", (double)value );
                    entity->KeyValueFromString( name, number );
                }
                else valid = false;
                break;
            case FIELD_CSTRING:
                entity->KeyValueFromString( name, value );
                break;
            case FIELD_BOOLEAN:
                entity->KeyValueFromString( name, (bool)value ? "1" : "0" );
                break;
            case FIELD_HSCRIPT:
                // Numeric keys in a nested table represent repeated values of the parent key.
                valid = ParseSpawnTable( entity, (HSCRIPT)value, name, depth + 1, budget );
                break;
            default:
                Warning( "Unsupported KeyValue type for key %s (type %s)\n", name, ScriptFieldTypeName( value.GetType() ) );
                break;
            }
        }
        g_pScriptVM->ReleaseValue( key );
        g_pScriptVM->ReleaseValue( value );
        if ( !valid ) return false;
    }
    return true;
}

//// @todo: rewrite there 4 to not need classname everywhere since it is always in the spawntable!
//-----------------------------------------------------------------------------
static CBaseEntity *VScript_ParseEntity( const char *pszClassname, HSCRIPT hSpawnTable )
{
	if ( !pszClassname || !*pszClassname || !g_pScriptVM || !IsValid( hSpawnTable ) || !g_pScriptVM->IsTable( hSpawnTable ) ) return NULL;
	CBaseEntity *pEntity = CreateEntityByName( pszClassname );
	if ( !pEntity )
	{
		Warning( "Cannot spawn entity %s\n", pszClassname );
		return NULL;
	}

	int budget = 65536;
	if ( !ParseSpawnTable( pEntity, hSpawnTable, NULL, 0, budget ) )
	{
		Warning( "Invalid spawn table for %s\n", pszClassname );
		UTIL_Remove( pEntity );
		return NULL;
	}
	return pEntity;
}

//-----------------------------------------------------------------------------
CBaseEntity *ScriptCreateEntityFromTable( const char *pszClassname, HSCRIPT hSpawnTable )
{
	CBaseEntity *pEntity = VScript_ParseEntity( pszClassname, hSpawnTable );

	if ( pEntity && TheDirector && TheDirector->GetChallengeMode() )
		TheDirector->GetChallengeMode()->RecordScriptSpawnedEntity( pEntity );

	return pEntity;
}

//-----------------------------------------------------------------------------
static HSCRIPT Script_SpawnEntityFromTable( const char *pszName, HSCRIPT spawn_table )
{
	CBaseEntity *pEntity = ScriptCreateEntityFromTable( pszName, spawn_table );
	if ( !pEntity )
		return 0;

	EHANDLE entity( pEntity );
	pEntity->Precache();
	if ( !entity.Get() || entity->IsMarkedForDeletion() || DispatchSpawn( entity.Get() ) < 0 ) return NULL;
	if ( !entity.Get() || entity->IsMarkedForDeletion() ) return NULL;
	entity->Activate();
	return entity.Get() && !entity->IsMarkedForDeletion() ? ToHScript( entity.Get() ) : NULL;
}

//-----------------------------------------------------------------------------
static bool Script_SpawnEntityGroupFromTable( HSCRIPT groupSpawnTables )
{
    if ( !g_pScriptVM || !IsValid( groupSpawnTables ) || !g_pScriptVM->IsTable( groupSpawnTables ) ) return false;
    const int count = g_pScriptVM->GetNumTableEntries( groupSpawnTables );
    if ( count < 0 || count > MAX_EDICTS ) return false;
    CUtlVector<HierarchicalSpawn_t> spawnList;
    spawnList.EnsureCapacity( count );
    int iter = 0;
    bool allCreated = true;
    for ( int i = 0; i < count; ++i )
    {
        ScriptVariant_t key, value, classname, spawnTable;
        iter = g_pScriptVM->GetKeyValue( groupSpawnTables, iter, &key, &value );
        if ( iter < 0 ) { allCreated = false; break; }
        CBaseEntity *entity = NULL;
        if ( value.GetType() == FIELD_HSCRIPT && IsValid( (HSCRIPT)value ) && g_pScriptVM->IsTable( value ) &&
             g_pScriptVM->GetKeyValue( value, 0, &classname, &spawnTable ) >= 0 &&
             classname.GetType() == FIELD_CSTRING && spawnTable.GetType() == FIELD_HSCRIPT )
        {
            entity = ScriptCreateEntityFromTable( classname, spawnTable );
        }
        if ( entity )
        {
            HierarchicalSpawn_t entry = {};
            entry.m_pEntity = entity;
            spawnList.AddToTail( entry );
        }
        else
        {
            allCreated = false;
            Warning( "Failed to create an entity from script spawn group\n" );
        }
        g_pScriptVM->ReleaseValue( key );
        g_pScriptVM->ReleaseValue( value );
        g_pScriptVM->ReleaseValue( classname );
        g_pScriptVM->ReleaseValue( spawnTable );
    }
    if ( spawnList.Count() ) SpawnHierarchicalList( spawnList.Count(), spawnList.Base(), true );
    return allCreated;
}

//-----------------------------------------------------------------------------
static void Script_EmitSoundOn( const char *pszSoundName, HSCRIPT hEnt )
{
	CBaseEntity *pEnt = ToEnt( hEnt );
	if ( pEnt )
	{
		pEnt->EmitSound( pszSoundName );
	}
}


//-----------------------------------------------------------------------------
static void Script_StopSoundOn( const char *pszSoundName, HSCRIPT hEnt )
{
	CBaseEntity *pEnt = ToEnt( hEnt );
	if ( pEnt )
	{
		pEnt->StopSound( pszSoundName );
	}
}


//-----------------------------------------------------------------------------
static void Script_EmitSoundOnClient( const char *pszSoundName, HSCRIPT hEnt )
{
	CBaseEntity *pEnt = ToEnt( hEnt );
	if ( pEnt && pEnt->IsPlayer() )
	{
		CSingleUserRecipientFilter filter( ToBasePlayer( pEnt ) );
		pEnt->EmitSound( filter, pEnt->entindex(), pszSoundName );
	}
}


//-----------------------------------------------------------------------------
static float Script_GetCurrentFlowDistanceForPlayer( HSCRIPT hEnt )
{
	float flFlowDistance = 0.0f;
	CTerrorPlayer *pPlayer = ToTerrorPlayer( ToEnt( hEnt ) );
	if ( pPlayer )
	{
		flFlowDistance = pPlayer->GetFlowDistance();
	}

	return flFlowDistance;
}


//-----------------------------------------------------------------------------
static float Script_GetCurrentFlowPercentForPlayer( HSCRIPT hEnt )
{
	float flFlowPercent = 0.0f;
	CTerrorPlayer *pPlayer = ToTerrorPlayer( ToEnt( hEnt ) );
	if ( pPlayer )
	{
		flFlowPercent = TheTerrorNavMesh()->GetMaxFlowDistance() > 0 ? 100.0f * pPlayer->GetFlowDistance() / TheTerrorNavMesh()->GetMaxFlowDistance() : 0.0f;
	}

	return flFlowPercent;
}


//-----------------------------------------------------------------------------
static float Script_GetFlowDistanceForPosition( Vector vPosition )
{
	float flFlowDistance = 0.0f;

	TerrorNavArea *pArea = (TerrorNavArea*)TheTerrorNavMesh()->GetNearestNavArea( vPosition );
	if ( pArea )
	{
		flFlowDistance = pArea->GetFlowDistance( TerrorNavArea::INCREASING_AWAY_FROM_START );
	}

	return flFlowDistance;
}


//-----------------------------------------------------------------------------
static float Script_GetFlowPercentForPosition( Vector vPosition, bool bWhich )
{
	float flFlowPercent = 0.0f;

	TerrorNavArea *pArea = (TerrorNavArea*)TheTerrorNavMesh()->GetNearestNavArea( vPosition );
	if ( pArea )
	{
		if ( bWhich )
		{
			flFlowPercent = TheTerrorNavMesh()->GetMaxFlowDistance() > 0 ? 100.0f * pArea->GetFlowDistance( TerrorNavArea::INCREASING_AWAY_FROM_START ) / TheTerrorNavMesh()->GetMaxFlowDistance() : 0.0f;
		}
		else
		{
			flFlowPercent = TheTerrorNavMesh()->GetMaxFlowDistance() > 0 ? 100.0f * pArea->GetFlowDistance( TerrorNavArea::INCREASING_TOWARD_GOAL ) / TheTerrorNavMesh()->GetMaxFlowDistance() : 0.0f;
		}
	}

	return flFlowPercent;
}


//-----------------------------------------------------------------------------
static float Script_GetMaxFlowDistance()
{
	return TheTerrorNavMesh()->GetMaxFlowDistance();
}


//-----------------------------------------------------------------------------
static float Script_GetAverageSurvivorFlowDistance()
{
	AverageFlowDistance averageSurvivorFlow( TEAM_SURVIVOR, AverageFlowDistance::IGNORE_INCAPACITATED );
	ForEachSurvivor( averageSurvivorFlow );

	return averageSurvivorFlow.m_flow;
}


//-----------------------------------------------------------------------------
static bool Script_PrecacheItemFromTable( HSCRIPT hSpawnTable )
{
    if ( !g_pScriptVM || !IsValid( hSpawnTable ) || !g_pScriptVM->IsTable( hSpawnTable ) ) return false;
    ScriptVariant_t classname;
    if ( !g_pScriptVM->GetValue( hSpawnTable, "classname", &classname ) ) return false;
    CBaseEntity *entity = classname.GetType() == FIELD_CSTRING ? VScript_ParseEntity( classname, hSpawnTable ) : NULL;
    g_pScriptVM->ReleaseValue( classname );
    if ( !entity ) return false;
    EHANDLE handle( entity );
    const int status = DispatchSpawn( entity, false );
    if ( handle.Get() ) UTIL_Remove( handle.Get() );
    return status >= 0;
}

#ifdef TERROR
static void Script_HUDManageTimers( int iTimerId, int iOp, float fNewBase = 0.0f )
{
	TheDirector->GetChallengeMode()->GetScriptHud().HUDManageTimers( iTimerId, iOp, fNewBase );
}

static float Script_HUDReadTimer( int iTimerId )
{
	return TheDirector->GetChallengeMode()->GetScriptHud().HUDReadTimer( iTimerId );
}

static void Script_HUDSetLayout( HSCRIPT hHUDTable )
{
	TheDirector->GetChallengeMode()->GetScriptHud().HUDSetLayout( hHUDTable );
}

static void Script_HUDRefresh( void )
{
	TheDirector->GetChallengeMode()->GetScriptHud().HUDRefresh();
}

static void Script_HUDPlace( int iSlot, float fX, float fY, float fW, float fH )
{
	TheDirector->GetChallengeMode()->GetScriptHud().HUDSetPosition( iSlot, fX, fY, fW, fH );
}

static void Script_GetInvTable( HSCRIPT hEnt, HSCRIPT hTab )
{
	// Community issue #556: invalid entity or output table must not crash the VM.
	if ( !g_pScriptVM || !IsValid( hEnt ) || !IsValid( hTab ) || !g_pScriptVM->IsTable( hTab ) )
		return;

	CBaseEntity *pEnt = ToEnt( hEnt );
	CTerrorPlayer *pPlayer = dynamic_cast< CTerrorPlayer* >( pEnt );
	if ( !pPlayer || pPlayer->IsMarkedForDeletion() )
		return;

	char slotstr[64];
	ScriptVariant_t vEnt;

	for ( int i=WEAPON_NONE+1; i<WEAPON_MAX; ++i )
	{
		CTerrorWeapon *weapon = pPlayer->GetTerrorWeapon( (CSWeaponID)i );
		if ( !weapon )
			continue;

		// DevMsg( "slot %d weapon %s\n", weapon->GetSlot(), weapon->GetDebugName() );
		V_snprintf( slotstr, sizeof(slotstr), "slot%d", weapon->GetSlot() );
		vEnt = ToHScript( weapon );
		g_pScriptVM->SetValue( hTab, slotstr, vEnt );

		if ( weapon->GetSlot() == WEAPON_SLOT_FIRSTAID )
		{
			CBaseBackpackItem *pBackpackItem = dynamic_cast< CBaseBackpackItem * >( weapon );
			if ( pBackpackItem && pBackpackItem->IsPerformingAction() )
			{
				DevMsg("   is performing action!\n");
				continue;
			}
		}
	}

	CBaseEntity *pHeld = pPlayer->GetHeldEntity();
	if ( pHeld )
	{
		DevMsg( "Holding %s\n", pHeld->GetDebugName() );
		vEnt = ToHScript( pHeld );
		g_pScriptVM->SetValue( hTab, "Held", vEnt );
	}
}

static void Script_SaveTable( const char *pName, HSCRIPT hTable )
{
	TheDirector->GetChallengeMode()->SaveScriptTable( pName, hTable );
}

static void Script_RestoreTable( const char *pName, HSCRIPT hTable )
{
	TheDirector->GetChallengeMode()->RestoreScriptTable( pName, hTable );
}

static void Script_ClearSavedTables( void )
{
	TheDirector->GetChallengeMode()->ClearSavedScriptTables();
}
#endif

static float Script_GetFriction( HSCRIPT hEnt )
{
	CBaseEntity *pEnt = ToEnt( hEnt );
	return pEnt->GetFriction();
}

static void Script_PickupObject( HSCRIPT hPlayer, HSCRIPT hEnt)
{
	CBaseEntity *pEnt  = ToEnt( hEnt );
	CBaseEntity *pBaseP = ToEnt( hPlayer );
	CTerrorPlayer *pPlayer = dynamic_cast< CTerrorPlayer* >(pBaseP);
	if (pPlayer)
		pPlayer->PickupObject( pEnt, false );
}

static void Script_DropSpit( Vector vOrigin )
{
	CSpitterProjectile::Create( vOrigin, QAngle( -90.0f, 0.0f, 0.0f ), Vector( 0.0f, 0.0f, -5.0f ), AngularImpulse( RandomFloat( -10, 10 ), RandomFloat( -10, 10 ), 0.0f ), NULL );	
}

static void Script_DropFire( Vector vOrigin )
{
	CMolotovProjectile::Create( vOrigin, QAngle( -90.0f, 0.0f, 0.0f ), Vector( 0.0f, 0.0f, -5.0f ), AngularImpulse( RandomFloat( -10, 10 ), RandomFloat( -10, 10 ), 0.0f ), NULL );	
}

static void Script_OverlayCircle( Vector vCenter, Vector vCol, float flAlpha, float flRad, bool bZTest, float flDur )
{
	NDebugOverlay::Circle( vCenter, Vector( 1, 0, 0 ), Vector( 0, -1, 0 ), flRad, vCol.x, vCol.y, vCol.z, flAlpha, bZTest, flDur);
}

static void Script_OverlayLine_vCol( Vector vStart, Vector vEnd, Vector vCol, bool bZTest, float flDur )
{
	NDebugOverlay::Line( vStart, vEnd, vCol.x, vCol.y, vCol.z, bZTest, flDur );
}

static void Script_OverlayBoxDirection( Vector vCenter, Vector vMin, Vector vMax, Vector vForward, Vector vCol, float flAlpha, float flDur )
{
	NDebugOverlay::BoxDirection( vCenter, vMin, vMax, vForward, vCol.x, vCol.y, vCol.z, flAlpha, flDur);
}

static void Script_OverlayClear( void )
{
	if (debugoverlay)
		debugoverlay->ClearAllOverlays();
	else
		DevMsg("No debugoverlay to clear with\n");
}

static void Script_GetInfectedStats( HSCRIPT hTable )
{
	LivePlayerCounter specialsAlive( TEAM_ZOMBIE );
	ForEachPlayer( specialsAlive );

	g_pScriptVM->SetValue( hTable, "Witches", TheDirector->GetWitchCount() );
	g_pScriptVM->SetValue( hTable, "Tanks", TheDirector->GetTankCount() );
	g_pScriptVM->SetValue( hTable, "Specials", specialsAlive.GetCount() );
	g_pScriptVM->SetValue( hTable, "Commons", TheDirector->GetTacticalServices()->GetCommonInfectedCount() );
	g_pScriptVM->SetValue( hTable, "SpecialsSpawned", TheZombieManager->GetTotalSpecialsSpawnedCount() );

	g_pScriptVM->SetValue( hTable, "PanicWaveSpecials", TheZombieManager->GetTotalSpecialsSpawnedThisWave() );
// 	for ( int i = 0; i < NUM_SPECIAL_ZOMBIES; i++ )
// 	{
// 		char cFieldName[] = "PanicWaveTypeX";
// 		cFieldName[V_strlen(cFieldName)-1] = '0' + i;
// 		g_pScriptVM->SetValue( hTable, "PanicWaveSpecials", TheZombieManager->GetSpecialsSpawnedThisWave( i ) );
// 	}
	// add intensity, counts, clocks? how far do we go?
}

static const Vector& Script_GetPhysVelocity( HSCRIPT hEnt )
{
	CBaseEntity *pEnt = ToEnt(hEnt);
	if ( pEnt->GetMoveType() == MOVETYPE_VPHYSICS )
	{
		static Vector vVel;
		pEnt->VPhysicsGetObject()->GetVelocity( &vVel, NULL);
		return vVel;
	}
	else
		return pEnt->GetAbsVelocity();
}

static const Vector& Script_GetPhysAngularVelocity( HSCRIPT hEnt )
{
	CBaseEntity *pEnt = ToEnt(hEnt);
	static Vector vAng = Vector(0,0,0);
	if ( pEnt->GetMoveType() == MOVETYPE_VPHYSICS )
	{
		pEnt->VPhysicsGetObject()->GetVelocity( NULL, &vAng);
	}
	else
	{
		QAngle qAng = pEnt->GetLocalAngularVelocity();
		vAng.x = qAng.x; vAng.y = qAng.y; vAng.z = qAng.z;
	}
	return vAng;
}

// the prototype in client.h is actually wrong
extern void Host_Say( edict_t *pEdict, const CCommand &args, bool teamonly );

static void Script_Say( HSCRIPT srcEnt, const char *pszStr, bool bTeamOnly = false )
{
	CCommand tmpArg;
	CBaseEntity *pEntity = ToEnt( srcEnt );

	// char tmp[1024];
	// V_snprintf(tmp,sizeof(tmp),"say%s %s",bT)
	
	tmpArg.Tokenize(pszStr);
	if ( pEntity )
	{
		//if (( pPlayer->LastTimePlayerTalked() + TALK_INTERVAL ) < gpGlobals->curtime) 
		Host_Say( pEntity->edict(), tmpArg, bTeamOnly);
		// pPlayer->NotePlayerTalked();
	}
	else
	{
		Host_Say( NULL, tmpArg, 0 );
	}
}

static ConVarRef ref_script_think_interval("sv_script_think_interval", "0.1");
static void Script_AddThinkToEnt( HSCRIPT srcEnt, const char *pszThinkFunc )
{
	CBaseEntity *pEntity = ToEnt( srcEnt );
	// this is horrifying
	if (pszThinkFunc)
	{
		pEntity->m_iszScriptThinkFunction = AllocPooledString( pszThinkFunc );
		pEntity->SetContextThink(&CBaseEntity::ScriptThink, gpGlobals->curtime + ref_script_think_interval.GetFloat(), "ScriptThink" );
	}
	else 
		pEntity->SetContextThink(NULL, 0, "ScriptThink" );  		//pEntity->m_iszScriptThinkFunction = NULL_STRING;
}

static void Script_StartAssault( void )
{
	TheNextBots().StartAssault();
}

static const char *Script_GetCharacterDisplayName( HSCRIPT hEnt )
{
	CTerrorPlayer *pPlayer = ToTerrorPlayer( ToEnt (hEnt) );
	return pPlayer && pPlayer->GetTeamNumber() == TEAM_SURVIVOR ? SurvivorCharacterDisplayName( pPlayer->GetCharacter() ) : "";
}

static HSCRIPT Script_GetPlayerFromUserID( int userID )
{
	CBasePlayer *pPlayer = UTIL_PlayerByUserId( userID );     // returns NULL if nonexistant
	// DevMsg("p.s. id %d player %x is %s\n", userID, pPlayer, engine->IsUserIDInUse( userID ) ? "InUse" : "NotInUse" );
	return pPlayer ? ToHScript( pPlayer ) : 0;
}

static HSCRIPT Script_GetPlayerFromCharacter( int survivor_type )
{
	CTerrorPlayer *pPlayer = CTerrorPlayer::GetPlayerByCharacter( SurvivorCharacterType( survivor_type ) );
	return pPlayer ? ToHScript( pPlayer ) : 0;
}

static bool Script_IsPlayerABot( HSCRIPT hEnt )
{
	CTerrorPlayer *pPlayer = ToTerrorPlayer( ToEnt( hEnt ) );
	return pPlayer ? pPlayer->IsBot() : false;
}

// Users have requested the ability to write to subdirectories of /ems/, so some extra
// validation will be needed to prevent writing to any locations outside the ems directory
template <size_t maxLenInChars> 
static bool CreateAndValidateFileLocation( char (&pDest)[maxLenInChars], const char *pFileName )
{
	// establish the ems directory
	char szFullEMSPath[MAX_PATH];
	g_pFullFileSystem->CreateDirHierarchy( "ems" );
	V_MakeAbsolutePath( szFullEMSPath, sizeof( szFullEMSPath ), "ems" );

	// Get the filepath, clean it up, and make it a subdir of /ems/
	char szPath[MAX_PATH];
	char szFullFilePath[MAX_PATH];
	char szFixedPathName[MAX_PATH];
	V_FixupPathName( szFixedPathName, sizeof( szFixedPathName ), pFileName );
	V_snprintf( szPath, sizeof( szPath ), "ems%c%s", CORRECT_PATH_SEPARATOR, szFixedPathName );
	V_MakeAbsolutePath( szFullFilePath, sizeof( szFullFilePath ), szPath );

	// Get the relative path, if possible
	char szRelativePath[MAX_PATH];
	bool bSuccess = V_MakeRelativePath( szFullFilePath, szFullEMSPath, szRelativePath, sizeof( szRelativePath ) );

	// Don't allow users to move outside the ems folder
	if ( !bSuccess || V_stristr( szRelativePath, ".." ) )
	{
		Warning( "Invalid file location: %s\n", szFullFilePath );
		return false;
	}

	// Now build the final path
	V_snprintf( pDest, maxLenInChars, "ems%c%s", CORRECT_PATH_SEPARATOR, szRelativePath );
	return true;
}

static bool Script_StringToFile( const char *pszFileName, const char *pszTmp )
{
	char szFilePath[MAX_PATH];
	if ( !CreateAndValidateFileLocation( szFilePath, pszFileName ) )
		return false;

	// Now create the directory tree
	char szPath[MAX_PATH];
	V_ExtractFilePath( szFilePath, szPath, sizeof( szPath ) );
	g_pFullFileSystem->CreateDirHierarchy( szPath );

	FileHandle_t hFile = g_pFullFileSystem->Open( szFilePath, "wt", "DEFAULT_WRITE_PATH" );  // is this failing and not allowing a rewrite?
	if (hFile == FILESYSTEM_INVALID_HANDLE )
	{
		Warning("Couldn't open %s (as %x) to write out the table\n", szFilePath, pszFileName );
		return false;
	}
//	int rval = 
	g_pFullFileSystem->Write( pszTmp, V_strlen(pszTmp)+1, hFile );
//	DevMsg("Think we wrote to %s rval is %d and size is %d\n", pszFileName, rval, V_strlen(pszTmp)+1 );
	g_pFullFileSystem->Close( hFile );
	return true;
}

static char fileReadBuf[16384];
static const char *Script_FileToString( const char *pszFileName )
{
	char szFilePath[MAX_PATH];
	if ( !CreateAndValidateFileLocation( szFilePath, pszFileName ) )
		return false;

	FileHandle_t hFile = g_pFullFileSystem->Open( szFilePath, "r", "DEFAULT_WRITE_PATH" );
	if (hFile == FILESYSTEM_INVALID_HANDLE )
		return NULL;

	g_pFullFileSystem->Seek( hFile, 0, FILESYSTEM_SEEK_TAIL );
	uint iFLen = g_pFullFileSystem->Tell( hFile );
	if ( iFLen > sizeof(fileReadBuf) )
	{
		Warning("File %s (from %s) is len %d too long for a ScriptFileRead\n", szFilePath, pszFileName, iFLen );
		return NULL;
	}
	g_pFullFileSystem->Seek( hFile, 0, FILESYSTEM_SEEK_HEAD );
	uint rval = g_pFullFileSystem->Read( fileReadBuf, iFLen, hFile);
	fileReadBuf[ rval ] = 0;  // null terminate the thing we just read!
	g_pFullFileSystem->Close( hFile );
//	DevMsg("Think we loaded, rval was %d and iflen was %d for file %s\n", rval, iFLen, pszFileName );
	return fileReadBuf;
}

static void Script_LoadMOTD( void )
{
	g_ServerGameDLL.LoadMessageOfTheDay();
}

// Inputs: start, end, mask, ignore  -- outputs: pos, fraction, hit, enthit, startsolid
static bool Script_TraceLine( HSCRIPT hTable )
{
	int mask = MASK_VISIBLE_AND_NPCS;
	int coll = COLLISION_GROUP_NONE;
	ScriptVariant_t rval;
	Vector vStart, vEnd;
	CBaseEntity *pIgnoreEnt = NULL;
	bool bNoParams = false;

    if ( !g_pScriptVM || !IsValid( hTable ) || !g_pScriptVM->IsTable( hTable ) )
        return false;
    if ( g_pScriptVM->GetValue( hTable, "start", &rval ) && rval.GetType() == FIELD_VECTOR )
        vStart = rval;
    else
        bNoParams = true;
    if ( g_pScriptVM->GetValue( hTable, "end", &rval ) && rval.GetType() == FIELD_VECTOR )
        vEnd = rval;
    else
        bNoParams = true;
	if (g_pScriptVM->GetValue( hTable, "mask", &rval ))
		mask = rval;
	if (bNoParams || !vStart.IsValid() || !vEnd.IsValid())
	{
		Warning("Invalid start or end in Script TraceLine call\n");
		DevMsg("Inputs: start, end, mask, ignore  -- outputs: pos, fraction, hit, enthit, startsolid");
		return false;
	}
	if (g_pScriptVM->GetValue( hTable, "ignore", &rval ))
	{
		pIgnoreEnt = ToEnt((HSCRIPT)rval);
	}
	trace_t tr;
	UTIL_TraceLine( vStart, vEnd, mask, pIgnoreEnt, coll, &tr );
	g_pScriptVM->SetValue( hTable, "fraction", tr.fraction );
	g_pScriptVM->SetValue( hTable, "hit", (tr.fraction != 1.0 || tr.startsolid ));
    // Clear stale output fields when a script reuses its trace table.
    g_pScriptVM->SetValue( hTable, "enthit", ToHScript( tr.m_pEnt ) );
    g_pScriptVM->SetValue( hTable, "startsolid", tr.startsolid );
	Vector vPos = vStart + ( tr.fraction * (vEnd - vStart));
	g_pScriptVM->SetValue( hTable, "pos", vPos);
	return true;
}

class NextBotCmdFunctor {
public:
	NextBotCmdFunctor( void )
	{
		m_pTarg = NULL;
		m_pvPos = NULL;
		m_bRetreat = false;
		m_bReset = false;
	}

	void SetTargetEntity( CBaseEntity *pTarg )
	{
		m_pTarg = pTarg;
	}

	void SetMoveTarget ( Vector *pvPos )
	{
		m_pvPos = pvPos;
	}

	// change this to a set a #def?
	void SetRetreat( )
	{
		m_bRetreat = true;
	}

	void SetAttack( )
	{
		m_bAttack = true;
	}

	void SetReset()
	{
		m_bReset = true;
	}

	bool operator() ( INextBot *bot )
	{
		if (bot != NULL)
		{
			if (m_bReset)
				bot->Reset();
			else if (m_bRetreat && m_pTarg)
				bot->OnCommandRetreat( m_pTarg );
			else if (m_bAttack && m_pTarg)
				bot->OnCommandAttack( m_pTarg );
			else if (m_pvPos)
				bot->OnCommandApproach( *m_pvPos );
			else
				Warning("No valid command for bot functor in CommandABot\n");
		}
		else
			Warning("Null bot passed to botcmd from script\n");
		return true;
	}

private:
	Vector *m_pvPos;
	CBaseEntity *m_pTarg;
	bool m_bRetreat;
	bool m_bAttack;
	bool m_bReset;
};

static bool Script_CommandABot( HSCRIPT hCmdTable )
{
	CBaseEntity *pBot = NULL, *pTarg = NULL;
	ScriptVariant_t rval;
	Vector vPos = Vector(0,0,0);
	bool bHavePos = false;
	int iCmd = 0;

	if (g_pScriptVM->GetValue( hCmdTable, "cmd", &rval ) )
		iCmd = rval;
	else
	{
		Warning("You can't CommandABot w/o a Command!\n");
		return false;
	}
	if (g_pScriptVM->GetValue( hCmdTable, "bot", &rval ) )
	{
		pBot = ToEnt( rval );
		if (pBot->MyNextBotPointer() == NULL)
		{
			Warning("You can't CommandABot a non-Bot! [%s]\n", pBot->GetDebugName() );
			return false;
		}

	}
	if (g_pScriptVM->GetValue( hCmdTable, "target", &rval ) )
		pTarg = ToEnt( rval );
	if (g_pScriptVM->GetValue( hCmdTable, "pos", &rval ) )
	{
		vPos = rval;
		bHavePos = true;
	}
	NextBotCmdFunctor botcmd;
	switch (iCmd)
	{
	case SCRIPT_BOT_CMD_MOVE:
		if (pTarg)
			vPos += pTarg->GetAbsOrigin();
		botcmd.SetMoveTarget(&vPos);
		break;
	case SCRIPT_BOT_CMD_ATTACK:
		if (!pTarg)
		{
			Warning("Cannot CommandABot to attack w/o a Target!\n");
			return false;
		}
		botcmd.SetTargetEntity(pTarg);
		botcmd.SetAttack();
		break;
	case SCRIPT_BOT_CMD_RETREAT:
		if (!pTarg)
		{
			Warning("Cannot CommandABot to retreat w/o a Threat entity!\n");
			return false;
		}
		botcmd.SetTargetEntity(pTarg);
		botcmd.SetRetreat();
		break;
	case SCRIPT_BOT_CMD_RESET:
		botcmd.SetReset();
		break;
	default:
		Warning("Invalid Command passed to CommandABot\n");
		return false;
		break;
	}
	if (pBot)
		botcmd( pBot->MyNextBotPointer() );
	else
		TheNextBots().ForEachBot( botcmd );
	return true;
}

// should we expose this?
//    int	CPlayerInfo::GetUserID() 

class NextBotCmdFlags {
public:
	NextBotCmdFlags( int flags )
	{
		m_flags = flags;
	}

	bool operator () ( INextBot *bot )
	{
		if (bot != NULL)
		{
			Infected *pInf = bot->GetEntity()->MyInfectedPointer();
			if (pInf)
			{
				pInf->RemoveInfectedFlags( INFECTED_FLAG_CANT_FEEL_SURVIVORS | INFECTED_FLAG_CANT_HEAR_SURVIVORS | INFECTED_FLAG_CANT_SEE_SURVIVORS );
				pInf->AddInfectedFlags( m_flags );
			}
		}
		else
			Warning("Null bot passed to botcmd from script\n");
		return true;
	}

private:
	int m_flags;
};

// this isnt enough though, need to clear current knowledge as well... hmmmm
static void Script_ReapplyInfectedFlags( int flags, HSCRIPT hEnt )
{
	CBaseEntity *pBot = ToEnt(hEnt);
	NextBotCmdFlags botflags(flags);
	if (pBot)
		botflags( pBot->MyNextBotPointer() );
	else
		TheNextBots().ForEachBot( botflags );
}

static int Script_GetFrameCount( void )
{
	return gpGlobals->framecount;
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------

bool VScriptServerInit()
{
	Assert( !g_pScriptVM );
	if( scriptmanager != NULL )
	{
		ScriptLanguage_t scriptLanguage = SL_DEFAULT;

		char const *pszScriptLanguage;
		if ( CommandLine()->CheckParm( "-scriptlang", &pszScriptLanguage ) )
		{
			if( !Q_stricmp(pszScriptLanguage, "gamemonkey") )
			{
				scriptLanguage = SL_GAMEMONKEY;
			}
			else if( !Q_stricmp(pszScriptLanguage, "squirrel") )
			{
				scriptLanguage = SL_SQUIRREL;
			}
			else
			{
				DevWarning("-server_script does not recognize a language named '%s'. virtual machine did NOT start.\n", pszScriptLanguage );
				scriptLanguage = SL_NONE;
			}

		}
		if( scriptLanguage != SL_NONE )
		{
			g_pScriptVM = scriptmanager->CreateVM( scriptLanguage );

			if ( ( script_attach_debugger_at_startup.GetBool() || CommandLine()->CheckParm( "-vscriptdebug" ) ) && g_pScriptVM )
			{
				g_pScriptVM->ConnectDebugger();
			}

			if( g_pScriptVM )
			{
				DevMsg("VSCRIPT: Started VScript virtual machine using script language '%s'\n", g_pScriptVM->GetLanguageName() );
				g_pScriptVM->SetErrorCallback( &VScriptServerScriptErrorFunc );

				ScriptRegisterFunctionNamed( g_pScriptVM, UTIL_ShowMessageAll, "ShowMessage", "Print a hud message on all clients" );
				ScriptRegisterFunction( g_pScriptVM, SendToConsole, "Send a string to the console as a client command" );
				ScriptRegisterFunction( g_pScriptVM, SendToServerConsole, "Send a string to the console as a server command" );
				ScriptRegisterFunction( g_pScriptVM, Time, "Get the current server time" );
#ifdef TERROR
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetCurrentMapName, "GetMapName", "Return the current map name." );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptDispatchParticleEffect, "DispatchParticleEffect", "Dispatches a one-off particle system (origin, direction vector)." );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptPrecacheParticleSystem, "PrecacheParticleSystem", "Precaches a particle system for later usage." );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptFrameTime, "FrameTime", "FrameTime" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptIntervalPerTick, "IntervalPerTick", "IntervalPerTick" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptMaxPlayers, "MaxPlayers", "MaxPlayers" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptIsDedicatedServer, "IsDedicatedServer", "IsDedicatedServer" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptIsServer, "IsServer", "IsServer" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptIsClient, "IsClient", "IsClient" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptGetDeveloperLevel, "GetDeveloperLevel", "GetDeveloperLevel" );
				ScriptRegisterFunctionNamed( g_pScriptVM, DoEntFireByInstanceHandle, "EntFireByHandle", "EntFireByHandle" );
				ScriptRegisterFunctionNamed( g_pScriptVM, TerrorHasPlayerControlledZombies, "HasPlayerControlledZombies", "Return whether the game mode has player-controlled infected." );
                ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetModelIndex, "GetModelIndex", "Return the index of a model by name." );
                ScriptRegisterFunctionNamed( g_pScriptVM, Script_PrecacheModel, "PrecacheModel", "Precache a model and return its index." );
                ScriptRegisterFunctionNamed( g_pScriptVM, Script_IsModelPrecached, "IsModelPrecached", "Check if the model is precached." );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptTLS_DebugDrawBoxAngles, "DebugDrawBoxAngles", "Draw an oriented debug box" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptTLS_ClientPrint, "ClientPrint", "Print a message to one player or all clients" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptTLS_PrecacheSound, "PrecacheSound", "Precache a sound sample" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptTLS_IsSoundPrecached, "IsSoundPrecached", "Return whether a sound sample is precached" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptTLS_GetSoundDuration, "GetSoundDuration", "Return sound duration" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptTLS_EmitAmbientSoundOn, "EmitAmbientSoundOn", "Play an ambient sound on an entity" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptTLS_StopAmbientSoundOn, "StopAmbientSoundOn", "Stop an ambient sound on an entity" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptTLS_SetFakeClientConVarValue, "SetFakeClientConVarValue", "Set a fake client userinfo variable" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptTLS_ScreenShake, "ScreenShake", "Start or stop screen shake" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptTLS_ScreenFade, "ScreenFade", "Start a screen fade" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptTLS_GetListenServerHost, "GetListenServerHost", "Get the local listen server host" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptRetail_FindRescueAreaTrigger, "FindRescueAreaTrigger", "FindRescueAreaTrigger" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptRetail_GetDifficulty, "GetDifficulty", "GetDifficulty" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptRetail_GetDifficultyString, "GetDifficultyString", "GetDifficultyString" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptRetail_HasConfigurableDifficultySetting, "HasConfigurableDifficultySetting", "HasConfigurableDifficultySetting" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptRetail_IsMissionFinalMap, "IsMissionFinalMap", "IsMissionFinalMap" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptRetail_GetScavengeItemsGoal, "GetScavengeItemsGoal", "GetScavengeItemsGoal" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptRetail_GetScavengeItemsRemaining, "GetScavengeItemsRemaining", "GetScavengeItemsRemaining" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptRetail_SetScavengeItemsGoal, "SetScavengeItemsGoal", "SetScavengeItemsGoal" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptRetail_SetScavengeItemsRemaining, "SetScavengeItemsRemaining", "SetScavengeItemsRemaining" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptRetail_LocalTime, "LocalTime", "LocalTime" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptRetail_QueueSpeak, "QueueSpeak", "QueueSpeak" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptRetail_RushVictim, "RushVictim", "RushVictim" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptRetail_ForceVersusStart, "ForceVersusStart", "ForceVersusStart" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptRetail_ForceSurvivalStart, "ForceSurvivalStart", "ForceSurvivalStart" );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptRetail_ForceScavengeStart, "ForceScavengeStart", "ForceScavengeStart" );
#endif
				ScriptRegisterFunction( g_pScriptVM, DoEntFire, SCRIPT_ALIAS( "EntFire", "Generate and entity i/o event" ) );
				ScriptRegisterFunction( g_pScriptVM, DoUniqueString, SCRIPT_ALIAS( "UniqueString", "Generate a string guaranteed to be unique across the life of the script VM, with an optional root string. Useful for adding data to tables when not sure what keys are already in use in that table." ) );
				ScriptRegisterFunction( g_pScriptVM, DoIncludeScript, "Execute a script (internal)" );
				ScriptRegisterFunction( g_pScriptVM, RegisterScriptGameEventListener, "Register as a listener for a game event from script." );
				ScriptRegisterFunction( g_pScriptVM, EntIndexToHScript, "Turn an entity index integer to an HScript representing that entity's script instance." );
				ScriptRegisterFunction( g_pScriptVM, PlayerInstanceFromIndex, "Get a script instance of a player by index." );
				ScriptRegisterFunctionNamed( g_pScriptVM, ScriptFireGameEvent, "FireGameEvent", "Fire a game event to a listening callback function in script. Parameters are passed in a squirrel table." );

				ScriptRegisterFunctionNamed( g_pScriptVM, Script_SpawnEntityFromTable, "SpawnEntityFromTable", "Spawn entity from KeyValues in table - 'name' is entity name, rest are KeyValues for spawn." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_SpawnEntityGroupFromTable, "SpawnEntityGroupFromTable", "Hierarchically spawn an entity group from a set of spawn tables." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_PrecacheItemFromTable, "PrecacheEntityFromTable", "Precache an entity from KeyValues in table" );

				ScriptRegisterFunction( g_pScriptVM, RotatePosition, "Rotate a Vector around a point." );
				ScriptRegisterFunction( g_pScriptVM, RotateOrientation, "Rotate a QAngle by another QAngle." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_EmitSoundOn, "EmitSoundOn", "Play named sound on Entity" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_EmitSoundOnClient, "EmitSoundOnClient", "Play named sound only on the client for the passed in player" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_StopSoundOn, "StopSoundOn", "Stop named sound on Entity" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetPhysVelocity, "GetPhysVelocity","Get Velocity for VPHYS or normal object" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetPhysAngularVelocity, "GetPhysAngularVelocity","Get Angular Velocity for VPHYS or normal object" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_Say, "Say", "Have Entity say string, and teamOnly or not" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetInfectedStats, "GetInfectedStats", "Fill passed in table with current stats about infected in the world" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_AddThinkToEnt, "AddThinkToEnt", "Adds a late bound think function to the C++ think tables for the obj" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_StartAssault, "StartAssault", "Tells all existing nextbots to swap into assault mode and not hide/dither/loiter" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_ZSpawn, "ZSpawn", "Does a z_spawn like spawn based on an input table" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetCharacterDisplayName, "GetCharacterDisplayName", "Return null if not a survivor, else the survivors 'real name'" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetFriction, "GetFriction", "Returns the Friction on a player entity, meaningless if not a player");

				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetPlayerFromCharacter, "GetPlayerFromCharacter", "Given a character type, return the entity, or null");
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetPlayerFromUserID, "GetPlayerFromUserID", "Given a user id, return the entity, or null");
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_IsPlayerABot, "IsPlayerABot", "Is this player/entity a bot");

				ScriptRegisterFunctionNamed( g_pScriptVM, NDebugOverlay::ScreenTextLine, "DebugDrawScreenTextLine", "Draw text with a line offset" );
				ScriptRegisterFunctionNamed( g_pScriptVM, NDebugOverlay::Text, "DebugDrawText", "Draw text in 3d (origin, text, bViewCheck, duration)" );
				ScriptRegisterFunctionNamed( g_pScriptVM, NDebugOverlay::Box, "DebugDrawBox", "Draw a debug overlay box" );
				ScriptRegisterFunctionNamed( g_pScriptVM, NDebugOverlay::Line, "DebugDrawLine", "Draw a debug overlay line" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_OverlayCircle, "DebugDrawCircle", "Draw a debug circle (center, rad, vRgb, a, ztest, duration)" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_OverlayLine_vCol, "DebugDrawLine_vCol", "Draw a debug line using color vec (start, end, vRgb, a, ztest, duration)" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_OverlayBoxDirection, "DebugDrawBoxDirection", "Draw a debug forward box (cent, min, max, forward, vRgb, a, duration)" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_OverlayClear, "DebugDrawClear", "Try to clear all the debug overlay info" );

				ScriptRegisterFunctionNamed( g_pScriptVM, CSpeechScriptBridge::Script_AddDecisionRule, "rr_AddDecisionRule", "Add a rule to the decision database." );
				ScriptRegisterFunctionNamed( g_pScriptVM, CSpeechScriptBridge::Script_FindBestResponse, "rr_QueryBestResponse", "Params: (entity, query) : tests 'query' against entity's response system and returns the best response found (or null if none found)." );
				ScriptRegisterFunctionNamed( g_pScriptVM, CSpeechScriptBridge::Script_CommitAIResponse, "rr_CommitAIResponse", "Commit the result of QueryBestResponse back to the given entity to play. Call with params (entity, airesponse)" );
				ScriptRegisterFunctionNamed( g_pScriptVM, CSpeechScriptBridge::Script_GetExpressers, "rr_GetResponseTargets", "Retrieve a table of all available expresser targets, in the form { name : handle, name: handle }." );

				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetCurrentFlowDistanceForPlayer, "GetCurrentFlowDistanceForPlayer", "Gets the distance of how far the given player has made it to the goal." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetCurrentFlowPercentForPlayer, "GetCurrentFlowPercentForPlayer", "Gets the percentage of how far the given player has made it to the goal." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetFlowDistanceForPosition, "GetFlowDistanceForPosition", "Gets distance from the start of the map for a given position." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetFlowPercentForPosition, "GetFlowPercentForPosition", "Gets the percent of where in the flow a given position is." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetMaxFlowDistance, "GetMaxFlowDistance", "Gets the max flow distance for the entire map." );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetAverageSurvivorFlowDistance, "GetAverageSurvivorFlowDistance", "Gets the average flow distance of all the survivors." );
#ifdef TERROR
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_HUDManageTimers, "HUDManageTimers", "Manage the system timers");
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_HUDReadTimer, "HUDReadTimer", "Read value from a system timer");
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_HUDSetLayout, "HUDSetLayout", "Pass the HUD definition table for your mode" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_HUDPlace, "HUDPlace", "Place the HUD element for Slot at X,Y,W,H" );

				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetInvTable, "GetInvTable", "Put Player's inventory data into a passed in table" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_RestoreTable, "RestoreTable", "Put saved data back into the passed in table" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_SaveTable, "SaveTable", "Save the passed in table" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_ClearSavedTables, "ClearSavedTables", "Remove all saved tables" );
#endif

				ScriptRegisterFunctionNamed( g_pScriptVM, Script_PickupObject, "PickupObject", "Have a player pickup a nearby named entity" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_DropSpit, "DropSpit", "Drop a spit pool from the specified location" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_DropFire, "DropFire", "Drop a fire pool from the specified location" );

				ScriptRegisterFunctionNamed( g_pScriptVM, Script_StringToFile, "StringToFile", "Store a string to a file for later reading" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_FileToString, "FileToString", "Reads a string from a file to send to script" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_LoadMOTD, "ReloadMOTD", "Reloads the MotD file" );

				ScriptRegisterFunctionNamed( g_pScriptVM, Script_TraceLine, "TraceLine", "Pass table - Inputs: start, end, mask, ignore  -- outputs: pos, fraction, hit, enthit, startsolid" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_CommandABot, "CommandABot", "Pass table - Inputs: bot, target, pos, cmd -- cmd BOT_CMD_MOVE, _ATTACK, _RETREAT, _RESET" );
				ScriptRegisterFunctionNamed( g_pScriptVM, Script_ReapplyInfectedFlags, "ReapplyInfectedFlags", "Apply passed flags to passed infected or all commons if 2nd param is null" );

				ScriptRegisterFunctionNamed( g_pScriptVM, Script_GetFrameCount, "GetFrameCount", "Returns the engines current frame count" );

#ifdef TERROR // @TODO: get rid of this pattern [2/13/2009 tom]
				g_pScriptVM->RegisterInstance( TheDirector, "Director" );
				g_pScriptVM->RegisterInstance( TheNavMesh, "NavMesh" );
				g_pScriptVM->RegisterInstance( &s_TerrorScriptNetProps, "NetProps" );
				g_pScriptVM->RegisterInstance( &s_TerrorScriptEntityOutputs, "EntityOutputs" );
				g_pScriptVM->RegisterInstance( &s_TerrorScriptResponseCriteria, "ResponseCriteria" );
#endif
				g_pScriptVM->RegisterInstance( &g_ScriptEntityIterator, "Entities" );
				g_pScriptVM->RegisterInstance( &g_ScriptConvars, "Convars" ) ;
				g_pScriptVM->RegisterClass( GetScriptDescForClass( CRuleScriptBridge ) ) ;
				g_pScriptVM->Run( g_Script_vscript_server );
				g_VScriptGameEventListener.Init();
				#ifdef TERROR
					SIWI_InitScripts();
#endif
					VScriptServerRunScript( "mapspawn", false );
#ifdef TERROR
				VScriptServerRunAddonScripts( "mapspawn_addon", NULL );
#endif

				// Initialize testbed rr decision engine from here until we think of a better place
				g_ExpresserRRScriptBridge.Init();

				return true;
			}
			else
			{
				DevWarning("VM Did not start!\n");
			}
		}
	}
	else
	{
		DevMsg("\nVSCRIPT: Scripting is disabled.\n");
	}
	g_pScriptVM = NULL;
	return false;
}

void VScriptServerTerm()
{
#ifdef TERROR
	SIWI_ShutdownScripts();
#endif
	if( g_pScriptVM != NULL )
	{
		if( g_pScriptVM )
		{
#ifdef TERROR // @TODO: get rid of this pattern [2/13/2009 tom]
			TheDirector->TermScripts();
			InvalidateAllNavScriptHandles();
#endif
			g_ExpresserRRScriptBridge.Term();
			scriptmanager->DestroyVM( g_pScriptVM );
			g_pScriptVM = NULL;
		}
	}
}

static HSCRIPT VScriptServerCompileScriptInternal( const char *pszScriptName, bool bWarnMissing, const char *absolutePath )
{
	g_ScriptLastCompileScriptMissing = false;

	if ( !g_pScriptVM )
	{
		return NULL;
	}

	static const char *pszClearExtensions[] =
	{
		"",		// SL_NONE
		".gm",	// SL_GAMEMONKEY
		".nut",	// SL_SQUIRREL
	};

	static const char *pszEncryptedExtensions[] =
	{
		"",		// SL_NONE
		".gmc",	// SL_GAMEMONKEY
		".nuc",	// SL_SQUIRREL
	};

	const char *pszClearVMExtension = pszClearExtensions[g_pScriptVM->GetLanguage()];
	const char *pszEncryptedVMExtension = pszEncryptedExtensions[g_pScriptVM->GetLanguage()];
	const char *pszIncomingExtension = V_strrchr( absolutePath ? absolutePath : pszScriptName, '.' );
	if ( pszIncomingExtension && ( V_strcmp( pszIncomingExtension, pszClearVMExtension ) != 0 ) && ( V_strcmp( pszIncomingExtension, pszEncryptedVMExtension ) != 0 ) )
	{
		Msg( "Script file type does not match VM type\n" );
		return NULL;
	}

	CFmtStr1024 clearScriptPath;
	CFmtStr1024 encryptedScriptPath;
	if ( absolutePath )
	{
		clearScriptPath.sprintf("%s", absolutePath);
		encryptedScriptPath.sprintf("%s", absolutePath);
	}
	else if ( pszIncomingExtension )
	{
		clearScriptPath.sprintf( "scripts/vscripts/%s", pszScriptName );
		encryptedScriptPath.sprintf( "scripts/vscripts/%s", pszScriptName );
	}
	else
	{	
		clearScriptPath.sprintf( "scripts/vscripts/%s%s", pszScriptName,  pszClearVMExtension );
		encryptedScriptPath.sprintf( "scripts/vscripts/%s%s", pszScriptName,  pszEncryptedVMExtension );
	}

	CUtlBuffer bufferScript;


	// Prefer the unencrypted form of the script if available
	bool bUseEncrypted = pszIncomingExtension && !V_stricmp(pszIncomingExtension, pszEncryptedVMExtension);
	bool bResult = filesystem->ReadFile( clearScriptPath, absolutePath ? NULL : "GAME", bufferScript );

	if( !bResult )
	{
		// Clear script file failed - try a compiled one
		bResult = !absolutePath && !pszIncomingExtension && filesystem->ReadFile( encryptedScriptPath, "GAME", bufferScript );

		if ( bResult )
		{
			// Found a compiled version of the script
			bUseEncrypted = true;
		}
		else
		{
			// No compiled one available - abort
			if ( bWarnMissing )
			{
				DevMsg( "Script not found (%s) \n", pszScriptName );
			}
			g_ScriptLastCompileScriptMissing = true;
			return NULL;
		}
	}

	// empty file - set the "missing, not failed compile" flag, then return NULL
	if (bufferScript.TellPut() == 0)
	{
		g_ScriptLastCompileScriptMissing = true;
		return NULL;
	}

	// If our buffer contains an encrypted script file let's decrypt
	if ( bUseEncrypted )
	{
		// This decryption key must match the encryption key used during the creation of the steam image in makepcgamedata.pl
		UTIL_DecodeICE( (unsigned char*) bufferScript.Base(), bufferScript.TellPut(), (const unsigned char *) "SDhfi878" );
	}

	bufferScript.PutChar(0);
	const char *pBase = (const char *) bufferScript.Base();
	if ( !pBase || !*pBase )
	{
		return NULL;
	}

	char szFullPath[MAX_PATH];
	const char *pFullPath = NULL;
	if ( absolutePath ) { V_strncpy(szFullPath, absolutePath, sizeof(szFullPath)); pFullPath = szFullPath; }
	else pFullPath = filesystem->RelativePathToFullPath( (bUseEncrypted ? encryptedScriptPath.Access() : clearScriptPath.Access()), "GAME", szFullPath, ARRAYSIZE( szFullPath ) );

	if ( !pFullPath )
	{
		//The reported name affects squirrel debugging. Breakpoints will not work if the relative path does not match up here and in the squirrel project.
		//We might want to always report the clear name. There's no clearly right way to do it since I don't believe we could possibly debug an encrypted file.
		V_strncpy( szFullPath, (bUseEncrypted ? encryptedScriptPath.Access() : clearScriptPath.Access()), ARRAYSIZE( szFullPath ) );
		pFullPath = szFullPath;
	}
	
	V_FixSlashes( szFullPath, '/' ); //all scripts paths use forward slashes for standardization

	HSCRIPT hScript = g_pScriptVM->CompileScript( pBase, szFullPath );
	if ( !hScript )
	{
		DevMsg("FAILED to compile and execute script file named %s\n", pszScriptName );
	}
	return hScript;
}

HSCRIPT VScriptServerCompileScript( const char *name, bool warn )
{
	return VScriptServerCompileScriptInternal(name, warn, NULL);
}

static int g_ScriptServerRunScriptDepth;
#ifdef TERROR

// TLS: run the optional script from every mounted addon, not just the first GAME match.
static bool IsMountedScriptAddonPath( const char *path, const char *root )
{
    if ( !root || !*root ) return false;
    char normalized[MAX_PATH], prefix[MAX_PATH];
    V_strncpy(normalized, path, sizeof(normalized));
    V_strncpy(prefix, root, sizeof(prefix));
    V_FixSlashes(normalized, '/');
    V_FixSlashes(prefix, '/');
    if ( V_strlen(prefix) >= sizeof(prefix) - 1 ) return false;
    V_AppendSlash(prefix, sizeof(prefix), '/');
    return !V_strnicmp(normalized, prefix, V_strlen(prefix));
}
void VScriptServerRunAddonScripts( const char *scriptName, HSCRIPT scope )
{
    if ( !g_pScriptVM || g_pScriptVM->GetLanguage() != SL_SQUIRREL || !scriptName || !*scriptName ) return;
    // Only engine-owned lifecycle hooks may invoke the absolute-path compiler.
    if ( V_stricmp(scriptName, "mapspawn_addon") && V_stricmp(scriptName, "scriptedmode_addon") &&
         V_stricmp(scriptName, "director_base_addon") && V_stricmp(scriptName, "response_testbed_addon") && V_stricmp(scriptName, "siwi_register_addon") ) return;
    char mod[MAX_PATH] = {}, localRoot[MAX_PATH] = {}, steamRoot[MAX_PATH] = {};
    filesystem->GetSearchPath("DEFAULT_WRITE_PATH", false, mod, sizeof(mod));
    if ( !mod[0] ) filesystem->GetSearchPath("MOD", false, mod, sizeof(mod));
    if ( char *sep = strchr(mod, ';') ) *sep = 0;
    if ( mod[0] ) V_ComposeFileName(mod, "addons", localRoot, sizeof(localRoot));
    filesystem->GetSearchPath(L4D2_ADDON_PATH_ID, false, steamRoot, sizeof(steamRoot));
    if ( char *sep = strchr(steamRoot, ';') ) *sep = 0;
    CUtlVector<CUtlString> clear, encrypted, executed;
    filesystem->FindFileAbsoluteList(clear, CFmtStr("scripts/vscripts/%s.nut", scriptName), "GAME");
    filesystem->FindFileAbsoluteList(encrypted, CFmtStr("scripts/vscripts/%s.nuc", scriptName), "GAME");
    // Exact-name enumeration can omit VPK entries. Probe the virtual path of
    // each mounted addon pack so a loose hook cannot mask the packed copies.
    CUtlVector<CUtlString> mountedPacks;
    filesystem->GetVPKFileNames( mountedPacks );
    FOR_EACH_VEC( mountedPacks, packIndex )
    {
        const char *pack = mountedPacks[packIndex].String();
        if ( !IsMountedScriptAddonPath( pack, localRoot ) && !IsMountedScriptAddonPath( pack, steamRoot ) )
            continue;

        char path[MAX_PATH];
        V_ComposeFileName( pack, CFmtStr( "scripts/vscripts/%s.nut", scriptName ), path, sizeof(path) );
        clear.AddToTail( path );
        V_ComposeFileName( pack, CFmtStr( "scripts/vscripts/%s.nuc", scriptName ), path, sizeof(path) );
        encrypted.AddToTail( path );
    }
    // Prefer .nut over .nuc for a given mounted package, preserving distinct addon copies.
    for ( int pass = 0; pass < 2; ++pass )
    {
        const CUtlVector<CUtlString> &files = pass ? encrypted : clear;
        FOR_EACH_VEC(files, i)
        {
            const char *file = files[i].String();
            if ( V_strlen(file) >= MAX_PATH || !V_IsAbsolutePath(file) ||
                 (!IsMountedScriptAddonPath(file, localRoot) && !IsMountedScriptAddonPath(file, steamRoot)) ) continue;
            char key[MAX_PATH];
            V_strncpy(key, file, sizeof(key));
            V_FixSlashes(key, '/');
            V_StripExtension(key, key, sizeof(key));
            bool duplicate = false;
            FOR_EACH_VEC(executed, j) if ( !V_stricmp(executed[j].String(), key) ) { duplicate = true; break; }
            if ( duplicate ) continue;
            if ( g_ScriptServerRunScriptDepth > 16 ) return;
            ++g_ScriptServerRunScriptDepth;
            HSCRIPT compiled = VScriptServerCompileScriptInternal(scriptName, false, file);
            if ( compiled )
            {
                executed.AddToTail(key);
                if ( g_pScriptVM->Run(compiled, scope) == SCRIPT_ERROR )
                    Warning("Error running addon script %s\n", file);
                g_pScriptVM->ReleaseScript(compiled);
            }
            --g_ScriptServerRunScriptDepth;
        }
    }
}

#endif

bool VScriptServerRunScript( const char *pszScriptName, HSCRIPT hScope, bool bWarnMissing )
{
	if ( !g_pScriptVM )
	{
		return false;
	}

	if ( !pszScriptName || !*pszScriptName )
	{
		Msg( "Cannot run script: NULL script name\n" );
		return false;
	}

	// Prevent infinite recursion in VM
	if ( g_ScriptServerRunScriptDepth > 16 )
	{
		Warning( "IncludeScript stack overflow\n" );
		return false;
	}

	g_ScriptServerRunScriptDepth++;
	HSCRIPT	hScript = VScriptServerCompileScript( pszScriptName, bWarnMissing );
	bool bSuccess = false;
	if ( hScript )
	{
		if ( gpGlobals->maxClients == 1 )  // dota removed this, perhaps to fix a multiplayer assert?
		{
			CBaseEntity *pPlayer = UTIL_GetLocalPlayer();
			if ( pPlayer )
			{
				g_pScriptVM->SetValue( "player", pPlayer->GetScriptInstance() );
			}
		}
		bSuccess = ( g_pScriptVM->Run( hScript, hScope ) != SCRIPT_ERROR );
		if ( !bSuccess )
		{
			DevMsg( "Error running script named %s\n", pszScriptName );
		}
		g_pScriptVM->ReleaseScript( hScript );
	}
	g_ScriptServerRunScriptDepth--;
	return bSuccess;
}

bool VScriptServerReplaceClosures( const char *pszScriptName, HSCRIPT hScope, bool bWarnMissing )
{
	if ( !g_pScriptVM )
	{
		return false;
	}

	HSCRIPT hReplaceClosuresFunc = g_pScriptVM->LookupFunction( "__ReplaceClosures" );
	if ( !hReplaceClosuresFunc )
	{
		return false;
	}
	HSCRIPT hNewScript =  VScriptServerCompileScript( pszScriptName, bWarnMissing );
	if ( !hNewScript )
	{
		g_pScriptVM->ReleaseFunction( hReplaceClosuresFunc );
		return false;
	}

	g_pScriptVM->Call( hReplaceClosuresFunc, NULL, true, NULL, hNewScript, hScope );
	g_pScriptVM->ReleaseFunction( hReplaceClosuresFunc );
	g_pScriptVM->ReleaseScript( hNewScript );
	return true;
}

bool g_bVscriptGameDebugEnabled;

void VScriptServerToggleGameDebug()
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	g_bVscriptGameDebugEnabled = !g_bVscriptGameDebugEnabled;
	Msg( "script_debug %s\n", (g_bVscriptGameDebugEnabled) ? "ON" : "OFF" );
	const char *pszFunction = ( g_bVscriptGameDebugEnabled ) ? "BeginScriptDebug" : "EndScriptDebug";
	HSCRIPT hFunction = g_pScriptVM->LookupFunction( pszFunction );
	if ( !hFunction )
		return;
	g_pScriptVM->ExecuteFunction( hFunction, NULL, 0, NULL, NULL, true );
	g_pScriptVM->ReleaseFunction( hFunction );
}


CON_COMMAND_F( script, "Run the text as a script", FCVAR_CHEAT )
{
	if ( !*args[1] )
	{
		Msg( "No script specified\n");
		return;
	}

	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	const char *pszScript = args.GetCommandString();
	pszScript += 6;

	while ( *pszScript == ' ' )
	{
		pszScript++;
	}

	if ( !*pszScript )
	{
		return;
	}

	if ( *pszScript != '\"' )
	{
		g_pScriptVM->Run( pszScript );
	}
	else
	{
		pszScript++;
		const char *pszEndQuote = pszScript;
		while ( *pszEndQuote !=  '\"' )
		{
			pszEndQuote++;
		}
		if ( !*pszEndQuote )
		{
			return;
		}
		*((char *)pszEndQuote) = 0;
		g_pScriptVM->Run( pszScript );
		*((char *)pszEndQuote) = '\"';
	}
}



CON_COMMAND_F( script_execute, "Run a vscript file", FCVAR_CHEAT )
{
	if ( !*args[1] )
	{
		Msg( "No script specified\n");
		return;
	}

	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	VScriptServerRunScript( args[1], true );
}

CON_COMMAND_F( script_attach_debugger, "Connect the vscript VM to the script debugger", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}
	g_pScriptVM->ConnectDebugger();
}

CON_COMMAND_F( script_debug, "Toggle the in-game script debug features", FCVAR_CHEAT )
{
	if ( tolower(*args[1]) == 'w'/*atch*/ )
	{
		g_pScriptVM->Run( "ScriptDebugDrawWatchesEnabled = !ScriptDebugDrawWatchesEnabled" );
		return;
	}
	else if ( tolower(*args[1]) == 'm'/*essages*/ )
	{
		g_pScriptVM->Run( "ScriptDebugDrawTextEnabled = !ScriptDebugDrawTextEnabled" );
		return;
	}

	VScriptServerToggleGameDebug();
}

CON_COMMAND_F( script_add_watch, "Add a watch to the game debug overlay", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugAddWatch( \"%s\" )", pszScript ) );
}

CON_COMMAND_F( script_remove_watch, "Remove a watch from the game debug overlay", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugRemoveWatch( \"%s\" )", pszScript ) );
}

CON_COMMAND_F( script_add_watch_pattern, "Add a watch to the game debug overlay", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugAddWatchPattern( \"%s\" )", pszScript ) );
}

CON_COMMAND_F( script_remove_watch_pattern, "Remove a watch from the game debug overlay", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugRemoveWatchPattern( \"%s\" )", pszScript ) );
}

CON_COMMAND_F( script_add_debug_filter, "Add a filter to the game debug overlay", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugAddTextFilter( \"%s\" )", pszScript ) );
}

CON_COMMAND_F( script_remove_debug_filter, "Remove a filter from the game debug overlay", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugRemoveTextFilter( \"%s\" )", pszScript ) );
}

CON_COMMAND_F( script_trace_enable, "Turn on a particular trace output by file or function name", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	if ( !*args[1] )
	{
		Msg( "No key specified\n");
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugAddTrace( \"%s\" )", pszScript ) );
}

CON_COMMAND_F( script_trace_disable, "Turn off a particular trace output by file or function name", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	if ( !*args[1] )
	{
		Msg( "No key specified\n");
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugRemoveTrace( \"%s\" )", pszScript ) );
}

CON_COMMAND_F( script_trace_enable_key, "Turn on a particular trace output by table/instance", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	if ( !*args[1] )
	{
		Msg( "No key specified\n");
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugAddTrace( %s )", pszScript ) );
}

CON_COMMAND_F( script_trace_disable_key, "Turn off a particular trace output by table/instance", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	if ( !*args[1] )
	{
		Msg( "No key specified\n");
		return;
	}

	const char *pszScript = args[1];
	g_pScriptVM->Run( CFmtStr( "ScriptDebugRemoveTrace( %s )", pszScript ) );
}

CON_COMMAND_F( script_trace_enable_all, "Turn on all trace output", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	g_pScriptVM->Run( "ScriptDebugTraceAll( true )" );
}

CON_COMMAND_F( script_trace_disable_all, "Turn off all trace output", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	g_pScriptVM->Run( "ScriptDebugTraceAll( false )" );
}

CON_COMMAND_F( script_clear_watches, "Clear all watches from the game debug overlay", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	g_pScriptVM->Run( "ScriptDebugClearWatches()" );
}

CON_COMMAND_F( script_find, "Find a key in the VM ", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	if ( !*args[1] )
	{
		Msg( "No key specified\n");
		return;
	}

	const char *pszFunction = "ScriptDebugDumpKeys";
	HSCRIPT hFunction = g_pScriptVM->LookupFunction( pszFunction );
	if ( !hFunction )
		return;
	g_pScriptVM->Call( hFunction, NULL, true, NULL, args[1] );
	g_pScriptVM->ReleaseFunction( hFunction );
}


CON_COMMAND_F( script_resurrect_unreachable, "Use the garbage collector to track down reference cycles", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	static int counter;

	if ( *args[1] )
		g_pScriptVM->CollectGarbage( args[1], true );
	else
		g_pScriptVM->CollectGarbage( CFmtStr( "ResurrectedUnreachables%d", ++counter ), true );
}


CON_COMMAND_F( script_reload_code, "Execute a vscript file, replacing existing functions with the functions in the run script", FCVAR_CHEAT )
{
	if ( !*args[1] )
	{
		Msg( "No script specified\n");
		return;
	}

	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	VScriptServerReplaceClosures( args[1], NULL, true );
}

CON_COMMAND_F( script_reload_enity_code, "Execute all of this entity's VScripts, replacing existing functions with the functions in the run scripts", FCVAR_CHEAT )
{
	extern CBaseEntity *GetNextCommandEntity( CBasePlayer *pPlayer, const char *name, CBaseEntity *ent );

	const char *pszTarget = "";
	if ( *args[1] )
	{
		pszTarget = args[1];
	}

	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	CBasePlayer *pPlayer = UTIL_GetCommandClient();
	if ( !pPlayer )
		return;

	CBaseEntity *pEntity = NULL;
	while ( (pEntity = GetNextCommandEntity( pPlayer, pszTarget, pEntity )) != NULL )
	{
		if ( pEntity->m_ScriptScope.IsInitialized() && pEntity->m_iszVScripts != NULL_STRING )
		{
			char szScriptsList[255];
			Q_strcpy( szScriptsList, STRING(pEntity->m_iszVScripts) );
			CUtlStringList szScripts;
			V_SplitString( szScriptsList, " ", szScripts);

			for( int i = 0 ; i < szScripts.Count() ; i++ )
			{
				VScriptServerReplaceClosures( szScripts[i], pEntity->m_ScriptScope, true );
			}
		}
	}
}

CON_COMMAND_F( script_reload_think, "Execute an activation script, replacing existing functions with the functions in the run script", FCVAR_CHEAT )
{
	extern CBaseEntity *GetNextCommandEntity( CBasePlayer *pPlayer, const char *name, CBaseEntity *ent );

	const char *pszTarget = "";
	if ( *args[1] )
	{
		pszTarget = args[1];
	}

	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}

	CBasePlayer *pPlayer = UTIL_GetCommandClient();
	if ( !pPlayer )
		return;

	CBaseEntity *pEntity = NULL;
	while ( (pEntity = GetNextCommandEntity( pPlayer, pszTarget, pEntity )) != NULL )
	{
		if ( pEntity->m_ScriptScope.IsInitialized() && pEntity->m_iszScriptThinkFunction != NULL_STRING )
		{
			VScriptServerReplaceClosures( STRING(pEntity->m_iszScriptThinkFunction), pEntity->m_ScriptScope, true );
		}
	}
}

CON_COMMAND_F( script_help, "Output help for script functions, optionally with a search string", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}
	const char *pszArg1 = "*";
	if ( *args[1] )
	{
		pszArg1 = args[1];
	}

	g_pScriptVM->Run( CFmtStr( "PrintHelp( \"%s\" );", pszArg1 ) );
}

CON_COMMAND_F( script_dump_all, "Dump the state of the VM to the console", FCVAR_CHEAT )
{
	if ( !g_pScriptVM )
	{
		Msg( "Scripting disabled or no server running\n" );
		return;
	}
	g_pScriptVM->DumpState();
}


class CVScriptGameSystem : public CAutoGameSystemPerFrame
{
public:
	// Inherited from IAutoServerSystem
	virtual void LevelInitPreEntity( void )
	{
		g_ScriptErrorScreenOverlay.Clear();
		VScriptServerInit();
		if ( g_bVscriptGameDebugEnabled )
		{
			g_bVscriptGameDebugEnabled = false;
			VScriptServerToggleGameDebug();
		}
	}

	virtual void LevelShutdownPostEntity( void )
	{
		if ( g_bVscriptGameDebugEnabled )
		{
			VScriptServerToggleGameDebug();
			g_bVscriptGameDebugEnabled = true; // set it for next server
		}
		VScriptServerTerm();
	}

	virtual void FrameUpdatePostEntityThink() 
	{ 
		if ( g_pScriptVM )
			g_pScriptVM->Frame( gpGlobals->curtime );

		g_ScriptErrorScreenOverlay.Draw();

		if ( g_pScriptVM && developer.GetBool() && g_bVscriptGameDebugEnabled )
		{
			// @TODO: cache the function [6/22/2012 tom]
			HSCRIPT function = g_pScriptVM->LookupFunction( "ScriptDebugDraw" );
			if ( function )
			{
				g_pScriptVM->Call( function, NULL );
				g_pScriptVM->ReleaseFunction( function );
			}
		}
	}

};

CVScriptGameSystem g_VScriptGameSystem;

static short VSCRIPT_SERVER_SAVE_RESTORE_VERSION = 2;


//-----------------------------------------------------------------------------

class CVScriptSaveRestoreBlockHandler : public CDefSaveRestoreBlockHandler
{
public:
	CVScriptSaveRestoreBlockHandler() :
		m_InstanceMap( DefLessFunc(const char *) )
	{
	}
	const char *GetBlockName()
	{
		return "VScriptServer";
	}

	//---------------------------------

	void Save( ISave *pSave )
	{
		pSave->StartBlock();

		int temp = g_pScriptVM != NULL;
		pSave->WriteInt( &temp );
		if ( g_pScriptVM )
		{
			temp = g_pScriptVM->GetLanguage();
			pSave->WriteInt( &temp );
			CUtlBuffer buffer;
			g_pScriptVM->WriteState( &buffer );
			temp = buffer.TellPut();
			pSave->WriteInt( &temp );
			if ( temp > 0 )
			{
				pSave->WriteData( (const char *)buffer.Base(), temp );
			}
		}

		pSave->EndBlock();
	}

	//---------------------------------

	void WriteSaveHeaders( ISave *pSave )
	{
		pSave->WriteShort( &VSCRIPT_SERVER_SAVE_RESTORE_VERSION );
	}

	//---------------------------------

	void ReadRestoreHeaders( IRestore *pRestore )
	{
		// No reason why any future version shouldn't try to retain backward compatability. The default here is to not do so.
		short version;
		pRestore->ReadShort( &version );
		m_fDoLoad = ( version == VSCRIPT_SERVER_SAVE_RESTORE_VERSION );
	}

	//---------------------------------

	void Restore( IRestore *pRestore, bool createPlayers )
	{
		if ( !m_fDoLoad && g_pScriptVM )
		{
			return;
		}
		CBaseEntity *pEnt = gEntList.FirstEnt();
		while ( pEnt )
		{
			if ( pEnt->m_iszScriptId != NULL_STRING )
			{
				g_pScriptVM->RegisterClass( pEnt->GetScriptDesc() );
				m_InstanceMap.Insert( STRING( pEnt->m_iszScriptId ), pEnt );
			}
			pEnt = gEntList.NextEnt( pEnt );
		}

		pRestore->StartBlock();
		if ( pRestore->ReadInt() && pRestore->ReadInt() == g_pScriptVM->GetLanguage() )
		{
			int nBytes = pRestore->ReadInt();
			if ( nBytes > 0 )
			{
				CUtlBuffer buffer;
				buffer.EnsureCapacity( nBytes );
				pRestore->ReadData( (char *)buffer.AccessForDirectRead( nBytes ), nBytes, 0 );
				g_pScriptVM->ReadState( &buffer );
			}
		}
		pRestore->EndBlock();
	}

	void PostRestore( void )
	{
		for ( int i = m_InstanceMap.FirstInorder(); i != m_InstanceMap.InvalidIndex(); i = m_InstanceMap.NextInorder( i ) )
		{
			CBaseEntity *pEnt = m_InstanceMap[i];
			if ( pEnt->m_hScriptInstance )
			{
				ScriptVariant_t variant;
				if ( g_pScriptVM->GetValue( STRING(pEnt->m_iszScriptId), &variant ) && variant.GetType() == FIELD_HSCRIPT )
				{
					pEnt->m_ScriptScope.Init( variant.m_hScript, CScriptScope::DONT_ADDREF );
				}
			}
			else
			{
				// Script system probably has no internal references
				pEnt->m_iszScriptId = NULL_STRING;
			}
		}
		m_InstanceMap.Purge();
	}


	CUtlMap<const char *, CBaseEntity *> m_InstanceMap;

private:
	bool m_fDoLoad;
};

//-----------------------------------------------------------------------------

CVScriptSaveRestoreBlockHandler g_VScriptSaveRestoreBlockHandler;

//-------------------------------------

ISaveRestoreBlockHandler *GetVScriptSaveRestoreBlockHandler()
{
	return &g_VScriptSaveRestoreBlockHandler;
}

//-----------------------------------------------------------------------------

bool CBaseEntityScriptInstanceHelper::ToString( void *p, char *pBuf, int bufSize )	
{
	CBaseEntity *pEntity = (CBaseEntity *)p;
	if ( pEntity->GetEntityName() != NULL_STRING )
	{
		V_snprintf( pBuf, bufSize, "([%d] %s: %s)", pEntity->entindex(), STRING(pEntity->m_iClassname), STRING( pEntity->GetEntityName() ) );
	}
	else
	{
		V_snprintf( pBuf, bufSize, "([%d] %s)", pEntity->entindex(), STRING(pEntity->m_iClassname) );
	}
	return true; 
}

void *CBaseEntityScriptInstanceHelper::BindOnRead( HSCRIPT hInstance, void *pOld, const char *pszId )
{
	int iEntity = g_VScriptSaveRestoreBlockHandler.m_InstanceMap.Find( pszId );
	if ( iEntity != g_VScriptSaveRestoreBlockHandler.m_InstanceMap.InvalidIndex() )
	{
		CBaseEntity *pEnt = g_VScriptSaveRestoreBlockHandler.m_InstanceMap[iEntity];
		pEnt->m_hScriptInstance = hInstance;
		return pEnt;
	}
	return NULL;
}


CBaseEntityScriptInstanceHelper g_BaseEntityScriptInstanceHelper;


