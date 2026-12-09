# L4D3 on the CSGO branch

- Source root is this directory. Previous game: C:/Users/jeffe/Downloads/l4d3-peru/source-sdk-2013-master/src.
- Read porting/STATUS.md and porting/import_manifest.json before continuing.
- Preserve original CSGO sources and VPCs; original/duplicate Visual Studio metadata was archived under porting/project_archive at the explicit user request (2026-10-23). Maintain everything-terror.sln and the separate *_terror VPCs.
- Terror changes to common engine/game files must be guarded with #ifdef TERROR.
- Never replace CSGO common files wholesale with CSS files. porting/legacy contains comparison snapshots only.
- Keep entities in their existing owning files. New entity pairs use PascalCase and must be registered in VPC.
- runtime/ holds build staging/libraries. The user explicitly requested ../game as the playable output (2026-10-23); DeployTerrorGame copies only Terror targets there. Preserve the previous game and original CSGO project outputs.
- Do not claim the game works until generation, compilation and launch have actually succeeded.
- The intended content prerequisite is installed L4D2; independence from CSGO is not yet verified.
