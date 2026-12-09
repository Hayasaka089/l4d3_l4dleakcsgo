//========= Copyright (c) 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef IGAMECLIENTEXPORTS_H
#define IGAMECLIENTEXPORTS_H
#ifdef _WIN32
#pragma once
#endif

#include "interface.h"

//-----------------------------------------------------------------------------
// Purpose: Exports a set of functions for the GameUI interface to interact with the game client
//-----------------------------------------------------------------------------
abstract_class IGameClientExports : public IBaseInterface
{
public:
	// ingame voice manipulation
	virtual bool IsPlayerGameVoiceMuted(int playerIndex) = 0;
	virtual void MutePlayerGameVoice(int playerIndex) = 0;
	virtual void UnmutePlayerGameVoice(int playerIndex) = 0;

	// notification of gameui state changes
	virtual void OnGameUIActivated() = 0;
	virtual void OnGameUIHidden() = 0;

#ifdef LEFT4DEAD
	// return the value of the #define TEAM_SURVIVOR
	virtual int GetTeamId_Survivor() = 0;
	// return the value of the #define TEAM_ZOMBIE
	virtual int GetTeamId_Infected() = 0;
	// get which team the player referenced by userId is on, TEAM_SURVIVOR or TEAM_ZOMBIE
	virtual bool GetPlayerTeamIdByUserId(int userId, int& foundPlayerTeamId) = 0;

	// get which character the player referenced by userId is using, SurvivorCharacterType
	virtual bool GetPlayerCharacterIdByUserId(int userId, int& foundPlayerCharacterId) = 0;

	// get which class the player referenced by userId is using, ZombieClassType
	virtual bool GetPlayerClassIdByUserId(int userId, int& foundPlayerClassId) = 0;
	// check whether or not the player is allowed to open the Choose Class UI for XBox
	virtual bool IsChooseClassAllowed() = 0;
	// precache a material
	virtual void PreloadMaterial(const char* materialName) = 0;

	// can the local player kick this entindex?
	virtual bool IsPlayerKickableByLocalPlayer(int iTargetEntIndex) = 0;
#endif

	// get alive state of the player referenced by userId
	virtual bool GetPlayerIsAliveUserId(int userId, bool& aliveState) = 0;

	// get num alive players on team
	virtual int GetNumPlayersAliveHumanPlayersOnTeam(int iTeam) = 0;

	//=============================================================================
	// HPE_BEGIN
	// [dwenger] Necessary for stats display
	//=============================================================================

	virtual void CreateAchievementsPanel(vgui::Panel* pParent) = 0;
	virtual void DisplayAchievementPanel() = 0;
	virtual void ShutdownAchievementPanel() = 0;
	virtual int GetAchievementsPanelMinWidth(void) const = 0;

	//=============================================================================
	// HPE_END
	//=============================================================================

	// if true, the gameui applies the blur effect
	virtual bool ClientWantsBlurEffect(void) = 0;
};

#define GAMECLIENTEXPORTS_INTERFACE_VERSION "GameClientExports001"


#endif // IGAMECLIENTEXPORTS_H