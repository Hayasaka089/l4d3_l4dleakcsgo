# Discord Social SDK for Windows x64

Download the native C++ package from **Discord Developer Portal → your application → Discord Social SDK → Downloads**. Extract its contents into the local `sdk/` directory so that `sdk/include/cdiscord.h`, `sdk/lib/release/discord_partner_sdk.lib`, and `sdk/bin/release/discord_partner_sdk.dll` exist. The Visual Studio build also accepts an extracted package path in the `TerrorDiscordSdkDir` property.

The x64 Terror build copies the SDK DLL beside the game's executable. The integration uses direct Rich Presence with the running Discord desktop client. Both architectures share the application ID defined in `game/client/terror/TerrorDiscordPresence.cpp`.

Win32 builds use the legacy Discord RPC SDK. The Social SDK binaries come from the application portal and are kept outside version control.
