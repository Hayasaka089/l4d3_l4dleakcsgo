// SupplyBox.cpp
// Supply Box for Survivors Vs Survivors
// Author: Hayasaka098, Copyright 2026 

#include "cbase.h"
#include "supplybox.h"
#include "terrorplayer.h"
#include "terrorgamerules.h"
#include "iservernetworkable.h"
#include "in_buttons.h"
#include "fmtstr.h"
#include "tier0/memdbgon.h"

LINK_ENTITY_TO_CLASS( info_supplybox_spawn, CSupplyBoxSpawn );
BEGIN_DATADESC( CSupplyBoxSpawn )
 DEFINE_KEYFIELD( m_iVisibleTeam, FIELD_INTEGER, "visibleteam" ),
 DEFINE_KEYFIELD( m_iWeight, FIELD_INTEGER, "weight" ),
END_DATADESC()
void CSupplyBoxSpawn::Precache() { UTIL_PrecacheOther( "prop_supplybox" ); }
void CSupplyBoxSpawn::Spawn() { BaseClass::Spawn(); Precache(); }

LINK_ENTITY_TO_CLASS( prop_supplybox, CSupplyBox );
PRECACHE_REGISTER( prop_supplybox );
IMPLEMENT_SERVERCLASS_ST( CSupplyBox, DT_SupplyBox )
	SendPropInt( SENDINFO(m_iPrice), 14, SPROP_UNSIGNED ),
	SendPropTime( SENDINFO(m_flReady) ),
 SendPropInt( SENDINFO(m_iVisibleTeam), 2, SPROP_UNSIGNED ),
END_SEND_TABLE()

static ConVar svs_supplybox_count( "svs_supplybox_count", "6", FCVAR_RELEASE, "Maximum number of authored supply spawn points selected per round.", true, 0, true, 16 );
static ConVar svs_supplybox_min_price( "svs_supplybox_min_price", "500", FCVAR_RELEASE, "Minimum default price.", true, 250, true, 10000 );
static ConVar svs_supplybox_max_price( "svs_supplybox_max_price", "1250", FCVAR_RELEASE, "Maximum default price.", true, 250, true, 10000 );
static ConVar svs_supplybox_open_time( "svs_supplybox_open_time", "2.8", FCVAR_RELEASE, "Seconds of continuous use.", true, 0.5f, true, 15 );
static ConVar svs_supplybox_cooldown( "svs_supplybox_cooldown", "25", FCVAR_RELEASE, "Seconds between purchases.", true, 5, true, 120 );

static const char * const s_model = "models/props/cs_militia/footlocker01_open.mdl";
static const char * const s_rewards[] =
{
	"weapon_pumpshotgun", "weapon_shotgun_chrome", "weapon_smg_silenced",
	"weapon_molotov", "weapon_pipe_bomb", "weapon_vomitjar",
	"weapon_pistol_magnum", "weapon_pain_pills", "weapon_adrenaline"
};

BEGIN_DATADESC( CSupplyBox )
	DEFINE_KEYFIELD( m_iMinPrice, FIELD_INTEGER, "minprice" ),
	DEFINE_KEYFIELD( m_iMaxPrice, FIELD_INTEGER, "maxprice" ),
	DEFINE_KEYFIELD( m_flOpenTime, FIELD_FLOAT, "opentime" ),
	DEFINE_KEYFIELD( m_flCooldown, FIELD_FLOAT, "cooldown" ),
	DEFINE_FIELD( m_iPrice, FIELD_INTEGER ),
	DEFINE_FIELD( m_flFinish, FIELD_TIME ),
	DEFINE_FIELD( m_flReady, FIELD_TIME ),
	DEFINE_KEYFIELD( m_iVisibleTeam, FIELD_INTEGER, "visibleteam" ),
	DEFINE_FIELD( m_iStartHealth, FIELD_INTEGER ),
	DEFINE_FIELD( m_hBuyer, FIELD_EHANDLE ),
	DEFINE_FIELD( m_hSpawnPoint, FIELD_EHANDLE ),
	DEFINE_OUTPUT( m_OnOpened, "OnOpened" ),
	DEFINE_OUTPUT( m_OnCancelled, "OnCancelled" ),
	DEFINE_FUNCTION( SupplyUse ),
	DEFINE_THINKFUNC( SupplyThink ),
END_DATADESC()

CSupplyBox::CSupplyBox()
{
	m_iMinPrice = m_iMaxPrice = 0;
	m_iPrice = 0;
	m_flReady = 0.0f;
	m_flOpenTime = m_flCooldown = m_flFinish = 0.0f;
 m_iVisibleTeam = 0;
	m_iStartHealth = 0;
}

void CSupplyBox::Precache()
{
	BaseClass::Precache();
	PrecacheModel( s_model );
	if ( GetModelName() != NULL_STRING )
		PrecacheModel( STRING( GetModelName() ) );
	for ( int i = 0; i < ARRAYSIZE( s_rewards ); ++i )
		UTIL_PrecacheOther( s_rewards[i] );
}

void CSupplyBox::RollPrice()
{
	int low = clamp( m_iMinPrice > 0 ? m_iMinPrice : svs_supplybox_min_price.GetInt(), 250, 10000 );
	int high = clamp( m_iMaxPrice > 0 ? m_iMaxPrice : svs_supplybox_max_price.GetInt(), low, 10000 );
	const int steps = ( high - low ) / 250;
	m_iPrice = low + 250 * RandomInt( 0, steps );
}

void CSupplyBox::Spawn()
{
	Precache();
	if ( !CTerrorGameRules::IsSurvivorsVsSurvivorsMode() )
	{
		UTIL_Remove( this );
		return;
	}
	BaseClass::Spawn();
	SetModel( GetModelName() != NULL_STRING ? STRING( GetModelName() ) : s_model );
	SetMoveType( MOVETYPE_NONE );
	SetSolid( SOLID_BBOX );
 m_iVisibleTeam = clamp( m_iVisibleTeam.Get(), 0, 2 );
 if ( m_iVisibleTeam.Get() != 0 ) AddSolidFlags( FSOLID_NOT_SOLID );
	SetCollisionGroup( COLLISION_GROUP_NONE );
	UTIL_SetSize( this, Vector(-22,-22,0), Vector(22,22,34) );
	RollPrice();
	SetUse( &CSupplyBox::SupplyUse );
	SetThink( &CSupplyBox::SupplyThink );
	SetNextThink( gpGlobals->curtime + 0.1f );
}

int CSupplyBox::ObjectCaps()
{
	return ( BaseClass::ObjectCaps() & ~FCAP_ACROSS_TRANSITION ) | FCAP_CONTINUOUS_USE | FCAP_USE_IN_RADIUS;
}

bool CSupplyBox::IsVisibleToTeam( int team ) const
{
 return m_iVisibleTeam.Get() == 0 ||
  ( m_iVisibleTeam.Get() == 1 && team == TEAM_SURVIVOR1 ) ||
  ( m_iVisibleTeam.Get() == 2 && team == TEAM_SURVIVOR2 );
}
int CSupplyBox::UpdateTransmitState()
{
 return SetTransmitState( FL_EDICT_FULLCHECK );
}
int CSupplyBox::ShouldTransmit( const CCheckTransmitInfo *pInfo )
{
 CBaseEntity *viewer = pInfo && pInfo->m_pClientEnt ? CBaseEntity::Instance( pInfo->m_pClientEnt ) : NULL;
 return viewer && IsVisibleToTeam( viewer->GetTeamNumber() ) ? FL_EDICT_PVSCHECK : FL_EDICT_DONTSEND;
}

bool CSupplyBox::CanPurchase( CTerrorPlayer *p ) const
{
	CTerrorGameRules *rules = TerrorGameRules();
	if ( !rules || !CTerrorGameRules::IsSurvivorsVsSurvivorsMode() ||
		rules->GetSvSWinner() != TEAM_UNASSIGNED || rules->GetSvSRoundEndTime() <= gpGlobals->curtime ||
		!p || !p->IsAlive() || p->IsBot() || !p->IsOnASurvivorTeam() || !IsVisibleToTeam( p->GetTeamNumber() ) || p->IsIncapacitated() ||
		p->GetObserverMode() != OBS_MODE_NONE || ( p->GetFlags() & FL_FROZEN ) ||
		(p->GetAbsOrigin() - GetAbsOrigin()).LengthSqr() > Square( 100.0f ) )
		return false;
	trace_t tr;
	UTIL_TraceLine( p->EyePosition(), WorldSpaceCenter(), MASK_SOLID, p, COLLISION_GROUP_NONE, &tr );
	return tr.fraction >= 1.0f || tr.m_pEnt == this;
}

void CSupplyBox::SupplyUse( CBaseEntity *activator, CBaseEntity *caller, USE_TYPE type, float value )
{
	CTerrorPlayer *p = ToTerrorPlayer( activator );
	if ( !CanPurchase( p ) || m_hBuyer.Get() )
		return;
	if ( gpGlobals->curtime < m_flReady || p->m_iSvSPoints.Get() < m_iPrice.Get() )
		return;
	if ( p->GetCurrentUseAction() != USE_ACTION_NONE )
		return;
	const float duration = clamp( m_flOpenTime > 0.0f ? m_flOpenTime : svs_supplybox_open_time.GetFloat(), 0.5f, 15.0f );
	p->StartUseAction( USE_ACTION_TIMED_BUTTON, this, duration, true );
	if ( p->GetCurrentUseAction() != USE_ACTION_TIMED_BUTTON || p->GetEntityIAmPerformingActionOn() != this )
		return;
	m_hBuyer = p;
	m_iStartHealth = p->GetHealth();
	m_flFinish = gpGlobals->curtime + duration;
	p->SetUseEntity( this );
}

void CSupplyBox::CancelPurchase()
{
	CTerrorPlayer *p = ToTerrorPlayer( m_hBuyer.Get() );
	m_hBuyer = NULL;
	m_flFinish = 0.0f;
	if ( p && p->GetCurrentUseAction() == USE_ACTION_TIMED_BUTTON && p->GetEntityIAmPerformingActionOn() == this )
	{
		p->StopUseActions();
		if ( p->GetUseEntity() == this )
			p->SetUseEntity( NULL );
	}
	if ( p ) m_OnCancelled.FireOutput( p, this );
}

bool CSupplyBox::SpawnReward()
{
	Vector pos;
	bool found = false;
	for ( int i = 0; i < 4; ++i )
	{
		const float angle = DEG2RAD( GetAbsAngles().y + 90.0f * i );
		pos = GetAbsOrigin() + Vector( cosf(angle)*52.0f, sinf(angle)*52.0f, 18.0f );
		trace_t tr;
		UTIL_TraceHull( pos, pos - Vector(0,0,48), Vector(-8,-8,0), Vector(8,8,12), MASK_SOLID, this, COLLISION_GROUP_NONE, &tr );
		if ( !tr.startsolid && !tr.allsolid && tr.DidHitWorld() && tr.plane.normal.z >= 0.6f )
		{
			pos = tr.endpos + Vector(0,0,4);
			found = true;
			break;
		}
	}
	if ( !found ) return false;
	CBaseEntity *reward = CBaseEntity::Create( s_rewards[ RandomInt(0,ARRAYSIZE(s_rewards)-1) ], pos, GetAbsAngles(), NULL );
	return reward && !reward->IsMarkedForDeletion();
}

void CSupplyBox::SupplyThink()
{
	SetNextThink( gpGlobals->curtime + 0.05f );
	if ( !m_hBuyer.Get() ) return;
	CTerrorPlayer *p = ToTerrorPlayer( m_hBuyer.Get() );
	if ( !CanPurchase(p) || !(p->m_nButtons & IN_USE) || p->GetHealth() < m_iStartHealth ||
		p->GetCurrentUseAction() != USE_ACTION_TIMED_BUTTON || p->GetEntityIAmPerformingActionOn() != this ||
		p->m_iSvSPoints.Get() < m_iPrice )
	{
		CancelPurchase();
		return;
	}
	if ( gpGlobals->curtime < m_flFinish ) return;
	if ( !SpawnReward() )
	{
		CancelPurchase();
		return;
	}
	p->m_iSvSPoints = p->m_iSvSPoints.Get() - m_iPrice;
	p->StopUseActions();
	if ( p->GetUseEntity() == this ) p->SetUseEntity( NULL );
	m_hBuyer = NULL;
	m_flFinish = 0.0f;
	m_flReady = gpGlobals->curtime + clamp( m_flCooldown > 0.0f ? m_flCooldown : svs_supplybox_cooldown.GetFloat(), 5.0f, 120.0f );
	RollPrice();
	m_OnOpened.FireOutput( p, this );
}

void CSupplyBox::UpdateOnRemove()
{
	CancelPurchase();
	BaseClass::UpdateOnRemove();
}

bool CSupplyBox::PrepareRound()
{
 // Only authored candidates are randomized. A direct prop_supplybox is
 // still supported for fixed placements. No arbitrary nav-mesh boxes.
 CBaseEntity *entity = NULL;
 while ( ( entity = gEntList.FindEntityByClassname(entity, "prop_supplybox") ) != NULL )
 {
  CSupplyBox *box = dynamic_cast<CSupplyBox *>(entity);
  if ( !box || box->IsMarkedForDeletion() ) continue;
  if ( box->m_hSpawnPoint.Get() != NULL )
  {
   UTIL_Remove( box );
   continue;
  }
  box->CancelPurchase();
  box->m_flReady = 0.0f;
  box->RollPrice();
 }

 CUtlVector<CSupplyBoxSpawn *> candidates;
 entity = NULL;
 while ( ( entity = gEntList.FindEntityByClassname(entity, "info_supplybox_spawn") ) != NULL )
 {
  CSupplyBoxSpawn *spot = dynamic_cast<CSupplyBoxSpawn *>(entity);
  if ( spot && !spot->IsMarkedForDeletion() && spot->m_iWeight > 0 )
   candidates.AddToTail( spot );
 }
 int spawned = 0;
 while ( candidates.Count() && spawned < svs_supplybox_count.GetInt() )
 {
  int total = 0;
  FOR_EACH_VEC( candidates, i ) total += clamp( candidates[i]->m_iWeight, 1, 100 );
  int ticket = RandomInt( 1, total );
  int index = 0;
  for ( ; index < candidates.Count()-1; ++index )
  {
   ticket -= clamp( candidates[index]->m_iWeight, 1, 100 );
   if ( ticket <= 0 ) break;
  }
  CSupplyBoxSpawn *spot = candidates[index];
  candidates.FastRemove( index );
  const Vector pos = spot->GetAbsOrigin();
  trace_t tr;
  UTIL_TraceHull( pos, pos, Vector(-22,-22,0), Vector(22,22,34), MASK_SOLID, spot, COLLISION_GROUP_NONE, &tr );
  if ( tr.startsolid || tr.allsolid ) continue;
  CSupplyBox *box = dynamic_cast<CSupplyBox *>( CreateEntityByName("prop_supplybox") );
  if ( !box ) continue;
  box->m_iVisibleTeam = clamp( spot->m_iVisibleTeam, 0, 2 );
  box->m_hSpawnPoint = spot;
  box->SetAbsOrigin( pos );
  box->SetAbsAngles( spot->GetAbsAngles() );
  DispatchSpawn( box );
  if ( !box->IsMarkedForDeletion() ) ++spawned;
 }
 return true;
}