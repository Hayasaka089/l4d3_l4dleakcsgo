"""Read-only regression audit for the supplied startup console and pickup/chat paths.
No compiler, game, Squirrel VM, or asset mutation.
"""
from pathlib import Path
import re
ROOT = Path(__file__).resolve().parents[2]
def read(name):
    return (ROOT / name).read_bytes().decode("latin1").replace("\r\n", "\n")
def body(text, start, end):
    return text.split(start, 1)[1].split(end, 1)[0]
client = read("game/client/vscript_client.cpp")
assert '#ifndef TERROR\n\t\t\t\tVScriptRunScript( "mapspawn", false );\n#endif' in client
server = read("game/server/vscript_server.cpp")
assert 'TerrorHasPlayerControlledZombies, "HasPlayerControlledZombies"' in server
assert 'return TerrorGameRules() && TerrorGameRules()->HasPlayerControlledZombies();' in server
assert server.index('TheDirector->RegisterScriptInstance()') < server.index('VScriptRunScript( "mapspawn", false )')
# The cached VM helper searches delegates with "in", then increments __vrefs.
# The inactive ChallengeScript table is deliberately plain, so it must never
# share the name used to create a VM-managed scope through that helper.
init = read("vscript/languages/squirrel/vsquirrel/init.nut")
assert 'if ( !(name in outer) )' in init and 'result.__vrefs += 1' in init
challenge = read("game/server/terror/Director/DirectorChallengeMode.cpp")
create = body(challenge, 'bool CDirectorChallengeMode::CreateScriptScope()', 'bool CDirectorChallengeMode::BeginScript(')
assert 'scopeName = "__TerrorChallengeScope"' in create
assert 'CreateScope( scopeName, parent )' in create
assert 'SetValue( parent, "ChallengeScript", m_hScript )' in create
assert 'CreateScope( "ChallengeScript"' not in create

chat = read("game/client/hud_basechat.cpp")
start = body(chat, 'void CBaseHudChat::StartMessageMode(', 'void CBaseHudChat::SetChatPrompt(')
assert 'm_pChatInput->GetInputPanel()->SetKeyBoardInputEnabled( true )' in start
assert 'm_pChatInput->GetInputPanel()->RequestFocus()' in start
assert 'SetVisible( true )' in start
prompt = body(chat, 'void CBaseHudChat::SetChatPrompt(', 'void CBaseHudChat::StopMessageMode(').split('#else', 1)[0]
assert 'FindSafe' not in prompt and '#L4D_Chat_Prompt_General' in prompt
entry = read("game/client/hud_basechat.h")
assert 'm_pHudChat->Send()' in entry and 'm_pHudChat->StopMessageMode()' in entry
assert 'engine->ServerCmd(szbuf, true)' in chat
fake = body(read("game/client/c_playerresource.cpp"), 'void C_PlayerResource::UpdateAsLocalizedFakePlayerName(', 'void C_PlayerResource::UpdatePlayerName(')
terror = fake.split('#ifdef TERROR',1)[1].split('#else',1)[0]
assert 'AllocPooledString( pchPlayerName )' in terror
assert 'g_pVGuiLocalize->Find' not in terror

weapon = read("game/shared/terror/weapons/TerrorWeapon.cpp")
deploy = body(weapon, 'bool CTerrorWeapon::Deploy()', 'void CTerrorWeapon::ItemBusyFrame()')
assert deploy.index('const bool deployed = BaseClass::Deploy()') < deploy.index('if ( deployed )') < deploy.index('SetContextThink( NULL, 0, "BaseCombatWeapon_HideThink" )')
base = read("game/shared/basecombatweapon_shared.cpp")
assert '#define HIDEWEAPON_THINK_CONTEXT' in base and '"BaseCombatWeapon_HideThink"' in base
assert 'SetContextThink( &CBaseCombatWeapon::HideThink' in base
base_deploy = body(base, 'bool CBaseCombatWeapon::DefaultDeploy(', 'bool CBaseCombatWeapon::Deploy(')
cs_deploy = body(read("game/shared/cstrike15/weapon_csbase.cpp"), 'bool CWeaponCSBase::DefaultDeploy(', 'void CWeaponCSBase::UpdateShieldState(')
assert 'HIDEWEAPON_THINK_CONTEXT' in base_deploy and 'HIDEWEAPON_THINK_CONTEXT' not in cs_deploy

# Original event registration: AE_HIDE_WEAPON=56; the Terror player
# handler returns immediately for56, rather than toggling the active gun.
import struct
binary = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
assert binary[0x43ce22:0x43ce2a] == bytes.fromhex('c744240438000000')
name = struct.unpack_from('<I', binary, 0x43ce2d)[0]
assert binary[name:binary.index(0, name)] == b'AE_HIDE_WEAPON'
native = Path('C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp').read_text(errors='replace')
handler = body(native, '//===== FUN_009dde30 @', '//=====')
assert "if (iVar1 == 0x38) {\n        return;" in handler
player = read('game/server/terror/TerrorPlayer.cpp')
animevent = body(player, 'void CTerrorPlayer::HandleAnimEvent(', '// FOOTSTEPS')
assert 'if ( FStrEq( pszEventName, "AE_HIDE_WEAPON" ) )\n\t\t\treturn;' in animevent
assert 'weapon->SetWeaponVisible' not in animevent

langs = []
for path in (ROOT.parent / 'game/left4dead3/resource').glob('l4d360ui_*.txt'):
    if path.name.startswith('l4d360ui_tu_'): continue
    data = path.read_bytes()
    enc = 'utf-16' if data.startswith((b'\xff\xfe',b'\xfe\xff')) else 'utf-8-sig'
    text = data.decode(enc)
    assert text.count('"L4D_Chat_Prompt_General"') == 1, path
    # Verify it is inside Tokens, ignoring braces embedded in localized strings.
    begin = re.search(r'"Tokens"\s*{', text, re.I).end()-1
    depth = 0
    for token in re.finditer(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|[{}]', text[begin:], re.S):
        value = token.group()
        if value == '{': depth += 1
        elif value == '}':
            depth -= 1
            if depth == 0:
                assert text.index('"L4D_Chat_Prompt_General"') < begin + token.start(), path
                break
    else: raise AssertionError(path)
    langs.append(path)
assert len(langs) == 29
print('PASS: startup VM realm, delegated scope collision, real infected-mode query, editable chat focus/localization, Terror bot names and redeploy hide-context cancellation.29 localized prompts. No build/runtime compatibility claim.')
