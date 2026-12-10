//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//
//
// Purpose:
//
//===========================================================================//

#ifndef MATCHEXT_TERROR_H
#define MATCHEXT_TERROR_H
#ifdef _WIN32
#pragma once
#endif

#include "tier0/platform.h"
#include "tier1/KeyValues.h"
#include "tier1/utlstringmap.h"
#include "tier1/utlvector.h"
#include "tier1/utlstring.h"
#include "tier1/interface.h"
#include "tier1/convar.h"
#include "tier2/tier2.h"
#if defined(_PS4)
#define TERROR_MATCH_API __attribute__((visibility("default")))
#elif defined(MATCHMAKING_DLL)
#define TERROR_MATCH_API __declspec( dllexport )
#else
#define TERROR_MATCH_API __declspec( dllimport )
#endif
#include "matchmaking/terror/imatchext_terror.h"

struct MissionChapterInfo_t
{
	int m_nChapter;                // Chapter index (1-based)
	CUtlString m_strMap;           // BSP name without extension
	CUtlString m_strDisplayName;   // Localized display name token
	CUtlString m_strImage;         // Image path
	int m_nX360Ctx;                // Xbox 360 context (-1 if none)
	bool m_bRevisitable;           // Hard Rain revisiting mechanic
	CUtlString m_strRevisitSource; // Source map for revisiting
	int m_nVersusCompletionScore;  // Versus completion score (0 if none)
};

// ============================================================
// Mission mode info - chapters for one game mode
// ============================================================
struct MissionModeInfo_t
{
	CUtlString m_strModeName; // "coop", "versus", "survival", "scavenge", etc.
	CUtlVector<MissionChapterInfo_t> m_Chapters;
};

// ============================================================
// Mission campaign info - parsed from a single mission file
// ============================================================
struct TERROR_MATCH_API MissionInfo_t
{
	CUtlString m_strFileName;     // e.g. "missions/campaign1.txt"
	CUtlString m_strName;         // Campaign ID: "L4D3C1", "L4D2C1", etc.
	int m_nVersion;               // Version number
	CUtlString m_strAuthor;       // Author
	CUtlString m_strWebsite;      // Website URL
	CUtlString m_strDisplayTitle; // Localized title token
	CUtlString m_strDescription;  // Localized description token
	CUtlString m_strImage;        // Campaign image path
	CUtlString m_strOuttroImage;  // Outro image path
	CUtlString m_strMeleeWeapons; // Semicolon-separated melee weapons
	int m_nSurvivorSet;           // 1=L4D1, 2=L4D2
	bool m_bAllowCola;            // Dead Center cola bottles
	bool m_bAllowDiesel;          // Hard Rain diesel fuel
	bool m_bNoWpnRestore;         // Don't keep weapons on wipe
	bool m_bNoFemaleBoomers;      // No female boomers
	bool m_bNoCSWeapons;          // No CS weapons (Germany)
	int m_nX360Ctx;               // Campaign-level Xbox 360 context

	// Poster data
	CUtlString m_strPosterImage;
	CUtlString m_strPosterImageWidescreen;
	bool m_bPosterFullscreen;
	CUtlString m_strPosterTitle;
	int m_nPosterTitleY;
	CUtlString m_strPosterTagline;
	int m_nPosterTaglineY;
	bool m_bL4D2Names;
	CUtlString m_strCharacterOrder;

	// Modes
	CUtlVector<MissionModeInfo_t> m_Modes;

	// Classification (set during loading, not from file)
	bool m_bBuiltin;    // true = official/base game mission
	bool m_bAddon;      // true = user-installed addon mission
	int m_nDLCRequired; // DLC mask required (0 = none)

	// Raw KeyValues preserved for unknown keys
	KeyValues *m_pRawKV;

	MissionInfo_t()
	    : m_pRawKV( NULL ), m_nVersion( 1 ), m_nSurvivorSet( 2 ), m_bAllowCola( false ),
	      m_bAllowDiesel( false ), m_bNoWpnRestore( false ), m_bNoFemaleBoomers( false ),
	      m_bNoCSWeapons( false ), m_nX360Ctx( -1 ), m_bPosterFullscreen( false ), m_nPosterTitleY( 0 ),
	      m_nPosterTaglineY( 0 ), m_bL4D2Names( false ), m_bBuiltin( true ), m_bAddon( false ),
	      m_nDLCRequired( 0 )
	{
	}

	~MissionInfo_t()
	{
		if ( m_pRawKV )
			m_pRawKV->deleteThis();
	}

	// Find a mode block by name, returns NULL if not found
	const MissionModeInfo_t *FindMode( const char *szModeName ) const;

	// Get the chapter info for a given mode and chapter index (1-based)
	const MissionChapterInfo_t *GetChapterInfo( const char *szModeName, int nChapter ) const;

	// Get the first chapter map for a given mode
	const char *GetFirstMap( const char *szModeName ) const;

	// Get the next chapter map after the given chapter index
	const char *GetNextMap( const char *szModeName, int nCurrentChapter ) const;

	// Check if this mission supports a given game mode
	bool SupportsMode( const char *szModeName ) const;
};


class TERROR_MATCH_API CMatchExtTerror : public IMatchExtTerror
{
	// Methods of IMatchExtTerror
  public:
	// Get server map information for the session settings
	virtual KeyValues *GetAllMissions();
	virtual KeyValues *GetMapInfo( KeyValues *pSettings, KeyValues **ppMissionInfo = NULL );
	virtual KeyValues *GetMapInfoByBspName( KeyValues *pSettings, char const *szBspMapName,
	                                        KeyValues **ppMissionInfo = NULL );

	KeyValues *GetAllModes();
	KeyValues *GetGameModeInfo( const char *mode = NULL );
	KeyValues *GetRandomMission( KeyValues *settings, uint64 dlcMask );

  public:
	void Initialize();
	void DebugPrint();

	void ParseMissionFromFile( char const *szFile, bool bBuiltIn );
	void MakeGameModeCopy( char const *szGameMode, char const *szCopyName );
	void ParseMissionFromFile( char const *szFile, bool bBuiltIn, uint64 fileID );
	void LoadGameModesFromFile( char const *szFile );
	void LoadCustomGameModes();

  public:
	CMatchExtTerror();
	~CMatchExtTerror();


	// Typed views adapt existing HUD/game rules callers to the Swarm KeyValues catalog.
	// Loading, validation, duplicates and mode copies remain in the Swarm implementation.
	void LoadMissions()
	{
		Initialize();
	}

	void ReloadMissions()
	{
		Initialize();
	}

	unsigned GetMissionRevision() const
	{
		return m_nMissionRevision;
	}

	const CUtlVector<MissionInfo_t *> &GetMissions() const;
	int GetMissionCount() const
	{
		return GetMissions().Count();
	}

	const MissionInfo_t *GetMissionByIndex( int index ) const;
	const MissionInfo_t *FindMissionByName( const char *name ) const;
	const MissionInfo_t *FindMissionByFileBasename( const char *name ) const;
	const MissionInfo_t *FindMissionByMap( const char *map ) const;
	const MissionInfo_t *ResolveCurrentMission( const char *map ) const
	{
		return FindMissionByMap( map );
	}

	const MissionChapterInfo_t *GetMapInfo( const char *campaign, const char *mode, int chapter,
	                                        const MissionInfo_t **mission = NULL ) const;
	const MissionChapterInfo_t *GetMapInfoFromSettings( KeyValues *settings,
	                                                    const MissionInfo_t **mission = NULL ) const;
	const MissionChapterInfo_t *GetMapInfoByBspName( const char *map,
	                                                 const MissionInfo_t **mission = NULL ) const;
	const char *ResolveMapName( const char *campaign, const char *mode, int chapter ) const;
	const MissionInfo_t *GetCurrentMission() const
	{
		return FindMissionByName( m_CurrentMission.Get() );
	}

	void SetCurrentMissionName( const char *name )
	{
		m_CurrentMission = name;
	}

	const char *GetCurrentMissionName() const
	{
		return m_CurrentMission.Get();
	}

	bool CampaignExists( const char *name ) const
	{
		return FindMissionByName( name ) || FindMissionByFileBasename( name );
	}

	bool MissionExists( const char *map ) const
	{
		return FindMissionByMap( map ) != NULL;
	}

	int GetNumChapters( const char *campaign, const char *mode ) const;
	void GetCampaignList( CUtlVector<const MissionInfo_t *> &out ) const;

  private:
	unsigned m_nMissionRevision;
	mutable CUtlVector<MissionInfo_t *> m_TypedMissions;
	CUtlString m_CurrentMission;
	KeyValues *m_pKeyValues;
	CUtlStringMap<KeyValues *> m_mapFilesLoaded;
	CUtlStringMap<KeyValues *> m_mapMissionsLoaded;
};

// Match extension singleton
extern TERROR_MATCH_API CMatchExtTerror *g_pMatchExtTerror;
TERROR_MATCH_API CMatchExtTerror &MatchExtTerror();
void *QueryTerrorL4DMatchExtension( const char *name );

#endif // MATCHEXT_L4D_H
