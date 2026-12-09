#ifndef TERROR_L4D2_DEPENDENCY_H
#define TERROR_L4D2_DEPENDENCY_H

#include "steam/steam_api.h"
#if defined(CLIENT_DLL) || defined(GAME_DLL)
#include "filesystem.h"
#include "tier1/strtools.h"
#endif

static const AppId_t TERROR_CONTENT_APPID = 550;

// Installation alone is not proof of a Steam license. Query both separately,
// including when the game is running under the Spacewar development App ID.
inline const char *TerrorCheckL4D2Dependency(ISteamApps *apps, char *directory, uint32 capacity)
{
	if (!directory || capacity < 2)
		return "L4D3_Error_InstallCheck";
	directory[0] = '\0';
	if (!apps)
		return "L4D3_Error_SteamLogin";
	if (!apps->BIsSubscribedApp(TERROR_CONTENT_APPID))
		return "L4D3_Error_LicenseRequired";
	if (!apps->BIsAppInstalled(TERROR_CONTENT_APPID))
		return "L4D3_Error_InstallRequired";
	uint32 length = apps->GetAppInstallDir(TERROR_CONTENT_APPID, directory, capacity);
	directory[capacity - 1] = '\0';
	if (!length || length >= capacity || !directory[0])
		return "L4D3_Error_InstallDirectory";
	return NULL;
}

#if defined(CLIENT_DLL) || defined(GAME_DLL)
inline bool TerrorMountL4D2Content(IFileSystem *files, ISteamApps *apps)
{
	char directory[4096];
	if (!files || TerrorCheckL4D2Dependency(apps, directory, sizeof(directory)))
		return false;
	// Mod overrides remain first; retail update/DLC precedence follows below.
	// L4D3: let HUD code read the retail atlas as a fallback for mod-only icons.
	files->MarkPathIDByRequestOnly("L4D2", true);
	const char *folders[] = { "update", "left4dead2_dlc3", "left4dead2_dlc2", "left4dead2_dlc1", "left4dead2" };
	for (int i = 0; i < ARRAYSIZE(folders); ++i)
	{
		char path[4096];
		Q_snprintf(path, sizeof(path), "%s/%s/pak01_dir.vpk", directory, folders[i]);
		if (files->FileExists(path))
		{
			files->AddSearchPath(path, "GAME", PATH_ADD_TO_TAIL);
			files->AddSearchPath(path, "L4D2", PATH_ADD_TO_TAIL);
		}
		Q_snprintf(path, sizeof(path), "%s/%s", directory, folders[i]);
		if (files->IsDirectory(path))
		{
			files->AddSearchPath(path, "GAME", PATH_ADD_TO_TAIL);
			files->AddSearchPath(path, "L4D2", PATH_ADD_TO_TAIL);
		}
	}
	return true;
}
#endif

#endif

