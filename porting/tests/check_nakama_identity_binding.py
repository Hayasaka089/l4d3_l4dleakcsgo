"""Exercise actual backend identity checks, without touching any database."""
import pathlib
import subprocess
import tempfile

root = pathlib.Path(__file__).resolve().parents[2]
module = (root / "game/shared/terror/Nakama/Modules/index.js").read_text(encoding="utf-8-sig")
source = module[module.index("function profileMetadata("):module.index("function beforeAuthenticateLocalProfile(")]
source += module[module.index("function trustedSteamBinding("):module.index("// Steam owns the ranking.")]
fixture = r'''
var id="76561198000000000", other="76561198000000001", row={}, metadata={steam_id:id};
if (!Array.prototype.indexOf) Array.prototype.indexOf=function(x){for(var i=0;i<this.length;i++)if(this[i]===x)return i;return -1;};
var nk={sqlQuery:function(sql,args){if(args[0]!=="test-user")throw Error("wrong user");return [row];},
usersGetId:function(ids){return [{metadata:metadata}];}};
var remote={userId:"test-user",clientIp:"203.0.113.1",env:{}};
var local={userId:"test-user",clientIp:"127.0.0.1",env:{LOCAL_PROFILE_KEY:"fixture"}};
var denied=0, checks=0;
function check(name, pass){checks++;if(!pass)denied++;WScript.Echo((pass?"PASS ":"FAIL ")+name);}
function rejects(fn){try{fn();return false;}catch(e){return true;}}
check("unbound remote metadata cannot authorize SteamID",rejects(function(){requirePlayerIdentity(remote,nk,id);}));
row={steam_id:other};
check("other native Steam binding rejected",rejects(function(){requirePlayerIdentity(remote,nk,id);}));
row={steam_id:id};
check("matching native Steam binding accepted",requirePlayerIdentity(remote,nk,id)===id);
check("different claimed ID rejected",rejects(function(){requirePlayerIdentity(remote,nk,other);}));
check("unauthenticated request denied",rejects(function(){requirePlayerIdentity({},nk,id);}));
row={custom_id:"steam-local-"+id};
check("local binding only accepted on provisioned loopback",requirePlayerIdentity(local,nk,id)===id);
check("local binding denied for remote callers",rejects(function(){requirePlayerIdentity(remote,nk,id);}));
check("local binding denied without local key",rejects(function(){requirePlayerIdentity({userId:"test-user",clientIp:"127.0.0.1",env:{}},nk,id);}));
local.clientIp="203.0.113.2";
check("local binding denied from other host even with local config",rejects(function(){requirePlayerIdentity(local,nk,id);}));
local.clientIp="127.0.0.1"; metadata.identity_superseded=true;
check("superseded account rejected",rejects(function(){requirePlayerIdentity(local,nk,id);}));
WScript.Echo("Checks: "+checks+", failed: "+denied); WScript.Quit(denied?1:0);
'''
with tempfile.TemporaryDirectory(prefix="nakama_identity_") as tmp:
    script = pathlib.Path(tmp) / "identity.js"
    script.write_text(source + fixture, encoding="utf-8")
    subprocess.run(["cscript.exe", "//nologo", str(script)], check=True)
