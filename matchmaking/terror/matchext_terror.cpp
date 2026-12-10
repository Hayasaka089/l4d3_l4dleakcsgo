//===== Copyright � 1996-2009, Valve Corporation, All rights reserved. ======//
//
// Purpose:
//
//===========================================================================//

#include "matchext_terror.h"
#include "mm_loading_metadata.h"
#include "mm_title_gamesettingsmgr.h"
#include "matchmaking/terror/terror_mode_metadata.h"
#include "vstdlib/random.h"


#include "utlvector.h"
#include "utlstringmap.h"
#include "fmtstr.h"
#include "filesystem.h"
#define L4D_MATCH_INTERFACE_ONLY
#include "matchmaking/left4dead/imatchext_l4d.h"
#undef L4D_MATCH_INTERFACE_ONLY

#define g_pFileSystem g_pFullFileSystem

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


CMatchExtTerror::CMatchExtTerror()
{
	m_nMissionRevision = 0;
	m_pKeyValues = NULL;
}

CMatchExtTerror::~CMatchExtTerror()
{
	m_TypedMissions.PurgeAndDeleteElements();
	if ( m_pKeyValues )
	{
		m_pKeyValues->deleteThis();
		m_pKeyValues = NULL;
	}
}

static CMatchExtTerror g_MatchExtTerror;
CMatchExtTerror &MatchExtTerror()
{
	return g_MatchExtTerror;
}
CMatchExtTerror *g_pMatchExtTerror = &g_MatchExtTerror;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CMatchExtTerror, IMatchExtTerror, IMATCHEXT_TERROR_INTERFACE,
                                   g_MatchExtTerror );
class CL4DMatchExtension final : public IMatchExtL4D
{
public:
	KeyValues *GetAllMissions() override { return g_MatchExtTerror.GetAllMissions(); }
	KeyValues *GetAllModes() override { return g_MatchExtTerror.GetAllModes(); }
	KeyValues *GetMapInfo( KeyValues *settings, KeyValues **mission ) override
	{
		return g_MatchExtTerror.GetMapInfo( settings, mission );
	}
	KeyValues *GetMapInfoByBspName( KeyValues *settings, const char *map, KeyValues **mission ) override
	{
		return g_MatchExtTerror.GetMapInfoByBspName( settings, map, mission );
	}
	KeyValues *GetGameModeInfo( const char *mode ) override { return g_MatchExtTerror.GetGameModeInfo( mode ); }
	KeyValues *GetRandomMission( KeyValues *settings, uint64 dlcMask ) override
	{
		return g_MatchExtTerror.GetRandomMission( settings, dlcMask );
	}
};
static CL4DMatchExtension s_L4DMatchExtension;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CL4DMatchExtension, IMatchExtL4D, IMATCHEXT_L4D_INTERFACE,
                                   s_L4DMatchExtension );

void *QueryTerrorL4DMatchExtension( const char *name )
{
	return name && !Q_strcmp( name, IMATCHEXT_L4D_INTERFACE )
	    ? static_cast<IMatchExtL4D *>( &s_L4DMatchExtension ) : NULL;
}



//
// Implementation
//

// Native catalog implementation is compiled from left4dead2/matchext_l4d.cpp.

const MissionModeInfo_t *MissionInfo_t::FindMode( const char *name ) const
{
	for ( int i = 0; i < m_Modes.Count(); ++i )
		if ( !Q_stricmp( m_Modes[i].m_strModeName.Get(), name ) )
			return &m_Modes[i];
	return NULL;
}

const MissionChapterInfo_t *MissionInfo_t::GetChapterInfo( const char *mode, int chapter ) const
{
	const MissionModeInfo_t *m = FindMode( mode );
	if ( m )
		for ( int i = 0; i < m->m_Chapters.Count(); ++i )
			if ( m->m_Chapters[i].m_nChapter == chapter )
				return &m->m_Chapters[i];
	return NULL;
}

const char *MissionInfo_t::GetFirstMap( const char *mode ) const
{
	const MissionChapterInfo_t *c = GetChapterInfo( mode, 1 );
	return c ? c->m_strMap.Get() : "";
}

const char *MissionInfo_t::GetNextMap( const char *mode, int chapter ) const
{
	const MissionChapterInfo_t *c = GetChapterInfo( mode, chapter + 1 );
	return c ? c->m_strMap.Get() : "";
}

bool MissionInfo_t::SupportsMode( const char *mode ) const
{
	return FindMode( mode ) != NULL;
}

const CUtlVector<MissionInfo_t *> &CMatchExtTerror::GetMissions() const
{
	if ( !m_pKeyValues )
		const_cast<CMatchExtTerror *>( this )->Initialize();
	if ( m_TypedMissions.Count() )
		return m_TypedMissions;
	KeyValues *all = const_cast<CMatchExtTerror *>( this )->GetAllMissions();
	for ( KeyValues *kv = all ? all->GetFirstTrueSubKey() : NULL; kv; kv = kv->GetNextTrueSubKey() )
	{
		MissionInfo_t *view = new MissionInfo_t;
		view->m_pRawKV = kv->MakeCopy();
		view->m_strName = kv->GetName();
		view->m_strFileName = kv->GetString( "cfgfile" );
		view->m_nVersion = kv->GetInt( "version", 1 );
		view->m_nSurvivorSet = GetTerrorMissionSurvivorSet( kv );
		view->m_bBuiltin = kv->GetBool( "builtin" );
		view->m_bAddon = !view->m_bBuiltin;
		view->m_nDLCRequired = kv->GetInt( "dlcrequired" );
		view->m_strAuthor = kv->GetString( "author" );
		view->m_strWebsite = kv->GetString( "website" );
		view->m_strDisplayTitle = kv->GetString( "displaytitle" );
		view->m_strDescription = kv->GetString( "description" );
		view->m_strImage = kv->GetString( "image" );
		view->m_strOuttroImage = kv->GetString( "outtroimage" );
		view->m_strMeleeWeapons = kv->GetString( "meleeweapons" );
		view->m_bAllowCola = kv->GetBool( "allow_cola" );
		view->m_bAllowDiesel = kv->GetBool( "allow_diesel" );
		view->m_bNoWpnRestore = kv->GetBool( "no_wpn_restore" );
		view->m_bNoFemaleBoomers = kv->GetBool( "no_female_boomers" );
		view->m_bNoCSWeapons = kv->GetBool( "no_cs_weapons" );
		KeyValues *poster = kv->FindKey( "poster" );
		if ( poster )
		{
			view->m_strPosterImage = poster->GetString( "posterImage" );
			view->m_strPosterImageWidescreen = poster->GetString( "posterImage_widescreen" );
			view->m_bPosterFullscreen = poster->GetBool( "fullscreen" );
			view->m_strPosterTitle = poster->GetString( "posterTitle" );
			view->m_nPosterTitleY = poster->GetInt( "posterTitle_y" );
			view->m_strPosterTagline = poster->GetString( "posterTagline" );
			view->m_nPosterTaglineY = poster->GetInt( "posterTagline_y" );
			view->m_bL4D2Names = poster->GetBool( "l4d2_names" );
			view->m_strCharacterOrder = poster->GetString( "character_order" );
		}
		KeyValues *modes = kv->FindKey( "modes" );
		for ( KeyValues *mode = modes ? modes->GetFirstTrueSubKey() : NULL; mode;
		      mode = mode->GetNextTrueSubKey() )
		{
			int i = view->m_Modes.AddToTail();
			MissionModeInfo_t &typed = view->m_Modes[i];
			typed.m_strModeName = mode->GetName();
			for ( int c = 1; c <= mode->GetInt( "chapters" ); ++c )
			{
				KeyValues *chapter = mode->FindKey( CFmtStr( "%d", c ) );
				if ( !chapter )
					continue;
				MissionChapterInfo_t value;
				value.m_nChapter = c;
				value.m_strMap = chapter->GetString( "map" );
				value.m_strDisplayName = chapter->GetString( "displayname" );
				value.m_strImage = chapter->GetString( "image" );
				value.m_nX360Ctx = chapter->GetInt( "x360ctx", -1 );
				value.m_bRevisitable = chapter->GetBool( "revisitable" );
				value.m_strRevisitSource = chapter->GetString( "revisit_source" );
				value.m_nVersusCompletionScore = chapter->GetInt( "VersusCompletionScore" );
				typed.m_Chapters.AddToTail( value );
			}
		}
		m_TypedMissions.AddToTail( view );
	}
	return m_TypedMissions;
}

const MissionInfo_t *CMatchExtTerror::GetMissionByIndex( int i ) const
{
	return GetMissions().IsValidIndex( i ) ? GetMissions()[i] : NULL;
}

const MissionInfo_t *CMatchExtTerror::FindMissionByName( const char *name ) const
{
	const CUtlVector<MissionInfo_t *> &all = GetMissions();
	for ( int i = 0; i < all.Count(); ++i )
		if ( !Q_stricmp( all[i]->m_strName.Get(), name ) )
			return all[i];
	return NULL;
}

const MissionInfo_t *CMatchExtTerror::FindMissionByFileBasename( const char *name ) const
{
	const CUtlVector<MissionInfo_t *> &all = GetMissions();
	for ( int i = 0; i < all.Count(); ++i )
	{
		char base[MAX_PATH];
		V_FileBase( all[i]->m_strFileName.Get(), base, sizeof( base ) );
		if ( !Q_stricmp( base, name ) )
			return all[i];
	}
	return NULL;
}

const MissionInfo_t *CMatchExtTerror::FindMissionByMap( const char *map ) const
{
	const CUtlVector<MissionInfo_t *> &all = GetMissions();
	for ( int i = 0; i < all.Count(); ++i )
		for ( int m = 0; m < all[i]->m_Modes.Count(); ++m )
			for ( int c = 0; c < all[i]->m_Modes[m].m_Chapters.Count(); ++c )
				if ( !Q_stricmp( all[i]->m_Modes[m].m_Chapters[c].m_strMap.Get(), map ) )
					return all[i];
	return NULL;
}

const MissionChapterInfo_t *CMatchExtTerror::GetMapInfo( const char *campaign, const char *mode, int chapter,
                                                         const MissionInfo_t **mission ) const
{
	KeyValues *settings = new KeyValues( "settings" );
	KeyValues::AutoDelete cleanup( settings );
	settings->SetString( "game/campaign", campaign );
	settings->SetString( "game/mode", mode );
	settings->SetInt( "game/chapter", chapter );
	return GetMapInfoFromSettings( settings, mission );
}

const MissionChapterInfo_t *CMatchExtTerror::GetMapInfoFromSettings( KeyValues *settings,
                                                                     const MissionInfo_t **mission ) const
{
	if ( mission )
		*mission = NULL;
	KeyValues *rawMission = NULL;
	KeyValues *raw = const_cast<CMatchExtTerror *>( this )->GetMapInfo( settings, &rawMission );
	const MissionInfo_t *typed = rawMission ? FindMissionByName( rawMission->GetName() ) : NULL;
	if ( mission )
		*mission = typed;
	return typed && raw ? typed->GetChapterInfo( ResolveMissionMode( settings->GetString( "game/mode" ) ),
	                                             raw->GetInt( "chapter" ) )
	                    : NULL;
}

const MissionChapterInfo_t *CMatchExtTerror::GetMapInfoByBspName( const char *map,
                                                                  const MissionInfo_t **mission ) const
{
	if ( mission )
		*mission = NULL;
	const MissionInfo_t *typed = FindMissionByMap( map );
	if ( !typed )
		return NULL;
	if ( mission )
		*mission = typed;
	for ( int m = 0; m < typed->m_Modes.Count(); ++m )
	{
		KeyValues *settings = new KeyValues( "settings" );
		KeyValues::AutoDelete cleanup( settings );
		settings->SetString( "game/mode", typed->m_Modes[m].m_strModeName.Get() );
		KeyValues *raw = const_cast<CMatchExtTerror *>( this )->GetMapInfoByBspName( settings, map, NULL );
		if ( raw )
			return typed->GetChapterInfo( ResolveMissionMode( settings->GetString( "game/mode" ) ),
			                              raw->GetInt( "chapter" ) );
	}
	return NULL;
}

const char *CMatchExtTerror::ResolveMapName( const char *campaign, const char *mode, int chapter ) const
{
	const MissionChapterInfo_t *info = GetMapInfo( campaign, mode, chapter );
	return info ? info->m_strMap.Get() : "";
}

int CMatchExtTerror::GetNumChapters( const char *campaign, const char *mode ) const
{
	const MissionInfo_t *mission = FindMissionByName( campaign );
	const MissionModeInfo_t *info = mission ? mission->FindMode( ResolveMissionMode( mode ) ) : NULL;
	return info ? info->m_Chapters.Count() : 0;
}

void CMatchExtTerror::GetCampaignList( CUtlVector<const MissionInfo_t *> &out ) const
{
	out.RemoveAll();
	const CUtlVector<MissionInfo_t *> &all = GetMissions();
	for ( int i = 0; i < all.Count(); ++i )
		out.AddToTail( all[i] );
}
