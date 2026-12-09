"""Guard the retail InterceptChat routing and zero-duration context fix.

This checks dispatch and source ordering; compilation and gameplay validation
are separate checks.
"""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
server = (ROOT / "game/server/vscript_server.cpp").read_bytes().decode("latin1")
header = (ROOT / "game/server/vscript_server.h").read_bytes().decode("latin1")
client = (ROOT / "game/server/client.cpp").read_bytes().decode("latin1")
entity = (ROOT / "game/server/baseentity.cpp").read_bytes().decode("latin1")

callback = server.split("bool VScriptAllowChat(", 1)[1].split(
    "static void TerrorEmitSoundOnClient(", 1
)[0]
assert 'LookupTerrorScriptFunction( g_pScriptVM, "InterceptChat", scope, false )' in callback
assert 'challenge->HasChallengeScript()' in callback
assert 'ScriptVariant_t( message )' in callback
assert 'ScriptVariant_t( ToHScript( speaker ) )' in callback
assert 'ExecuteFunction( function, args, 2, &value, reference, true )' in callback
assert 'value.GetType() == FIELD_BOOLEAN' in callback
assert 'g_pScriptVM->ReleaseFunction( function )' in callback
assert "bool relay = true;" in callback and "return relay;" in callback
assert "bool VScriptAllowChat( const char *message, CBaseEntity *speaker );" in header

host = client.split("void Host_Say(", 1)[1].split(
    "CON_COMMAND_F( say,", 1
)[0]
assert host.index('pPlayer->CheckChatText( p, 127 )') < host.index(
    "relayToOthers = VScriptAllowChat( p, pPlayer );"
)
assert host.index("relayToOthers = VScriptAllowChat( p, pPlayer );") < host.index(
    "for ( int i = 1; i <= gpGlobals->maxClients; i++ )"
)
assert host.index("if ( !relayToOthers )") < host.index(
    "client = ToBaseMultiplayerPlayer( UTIL_PlayerByIndex( i ) );"
)
assert host.index("if ( !relayToOthers )") < host.index(
    "// print to the sending client"
)
assert "#ifdef TERROR\n\t\tif ( !relayToOthers )" in host.replace("\r\n", "\n")

context = entity.split("void CBaseEntity::ScriptSetContext(", 1)[1].split(
    "void CBaseEntity::ScriptSetContextNum(", 1
)[0]
assert "duration <= 0.0f ? 0.0f : gpGlobals->curtime + duration" in context
assert "ScriptSetContext( name, text, duration );" in entity
expiry = entity.split("bool CBaseEntity::ContextExpired(", 1)[1].split(
    "int CBaseEntity::FindContextByName(", 1
)[0]
assert "if ( !m_ResponseContexts[ index ].m_fExpirationTime )" in expiry
assert "return false;" in expiry
print("PASS: retail chat callback forwarding and permanent-zero context source routes")
