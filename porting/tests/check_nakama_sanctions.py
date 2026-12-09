"""Run actual sanction JS functions against isolated, versioned storage.
No real account, network request, production credential, or storage mutation.
Windows Script Host provides an ES5-compatible JScript test runner.
"""
import pathlib
import subprocess
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
module = (ROOT / "game/shared/terror/Nakama/Modules/index.js").read_text(encoding="utf-8-sig")
source = module[module.index("var NCZ_SYSTEM"):module.index("function InitModule(")]
# Include actual RPC entrypoints, not replicas of their access checks.
source += module[module.index("function rpcSaveAchievement("):module.index("function requirePlayerIdentity(")]
source += module[module.index("function rpcSubmitSurvivalScore("):module.index("function rpcSyncPlayerProfile(")]
source += module[module.index("function rpcSubmitPlayerStatistics("):module.index("// System-owned records.")]
fixture = r'''
if (!Array.prototype.indexOf) Array.prototype.indexOf = function(x) {
    for(var i=0;i<this.length;i++) if(this[i]===x) return i; return -1;
};
// RPC payload serialization is not tested by this isolated policy fixture.
var JSON = {parse:function(x){return x;}, stringify:function(x){return x;}};
var clock=1000000000000; Date.now=function(){return clock;};
var db={},playerStorage={},version=0, conflict=false;
function clone(x) {
    if (x===null || typeof x!=='object') return x;
    var y=x instanceof Array?[]:{};
    for(var k in x) if(x.hasOwnProperty(k)) y[k]=clone(x[k]);
    return y;
}
var nk={
    storageList:function(owner,collection,limit,cursor){
        if(owner!==NCZ_SYSTEM||collection!==NCZ_COLLECTION||limit!==100)throw Error("invalid feed");
        var objects=[];
        for(var k in db)if(db.hasOwnProperty(k))objects.push({key:k,value:clone(db[k].value)});
        return {objects:objects,cursor:""};
    },
    storageRead:function(req){
        var r=req[0], system=r.collection===NCZ_COLLECTION;
        var store=system?db:playerStorage, k=system?r.key:r.userId+':'+r.collection+':'+r.key;
        return store[k]?[clone(store[k])]:[];
    },
    storageWrite:function(req){
        var w=req[0], system=w.collection===NCZ_COLLECTION;
        var store=system?db:playerStorage, k=system?w.key:w.userId+':'+w.collection+':'+w.key;
        if(conflict){conflict=false;throw Error("test conflict");}
        if(w.version==='*'?!!store[k]:(!store[k]||store[k].version!==w.version))throw Error("CAS");
        if(w.permissionWrite!==0 || (system ? w.permissionRead!==0||w.userId!==NCZ_SYSTEM :
            w.permissionRead!==1||w.userId!=="fixture-player"))throw Error("privacy");
        store[k]={value:clone(w.value),version:String(++version)};
        return [{version:store[k].version}];
    }
};
var ctx={env:{ANTICHEAT_SERVER_KEY:"fixture-only"}}, id="76561190000000000";
function requirePlayerIdentity(context, storage, claimed) {
    if (context.userId !== "fixture-player") throw Error("authentication required");
    if (claimed!==undefined && claimed!==id) throw Error("identity mismatch");
    return id;
}
function req(n,reason) {return {proof:"fixture-only",steam_id:id,reason:reason||"aim",request_id:("0000000000000000000000000000000"+n).slice(-32)};}
function check(){return rpcAnticheatCheck(ctx,null,nk,req(0));}
function confirm(n,reason){return rpcAnticheatConfirm(ctx,null,nk,req(n,reason));}
var failed=0, count=0;
function test(name,pass){count++;if(!pass)failed++; WScript.Echo((pass?"PASS ":"FAIL ")+name);}
function denied(fn){try{fn();return false;}catch(e){return true;}}
test("new player clear",check().status==="clear");
var playerCtx={userId:"fixture-player"};
var ACHIEVEMENTS={"1000":{name:"ACH_FIXTURE",goal:1}};
function onlineProgressAllowed(){return requireUnsanctionedPlayer(playerCtx,nk,id)===id;}
function progressionRejected(fn){try{fn();return false;}catch(e){return e.message==="Online progression unavailable during an active sanction.";}}
function blockedProgressRPCs(){
    return progressionRejected(function(){rpcSaveAchievement(playerCtx,null,nk,{id:1000,name:"ACH_FIXTURE",goal:1,count:1,achieved:true,steam_id:id});}) &&
        progressionRejected(function(){rpcSubmitSurvivalScore(playerCtx,null,nk,{map:"fixture",score:100,steam_id:id});}) &&
        progressionRejected(function(){rpcSubmitPlayerStatistics(playerCtx,null,nk,{steam_id:id});});
}
test("clear profile can submit online progress",onlineProgressAllowed());
var backupKey="fixture-player:SteamLeaderboardBackups:survival_c1m4_atrium";
function backup(score,rank,map){return rpcSubmitSurvivalScore(playerCtx,null,nk,{map:map||"c1m4_atrium",score:score,steam_rank:rank,steam_id:id});}
conflict=true;
test("Steam backup writes private Storage and retries CAS",backup(240000,10).status==="saved" && playerStorage[backupKey].value.score_ms===240000 && playerStorage[backupKey].value.steam_board==="l4d3_survival_c1m4_atrium");
test("backup is explicitly not independently Steam-verified",playerStorage[backupKey].value.steam_verified===false);
test("a lower observed score cannot overwrite the personal best",backup(180000,20).score_ms===240000 && playerStorage[backupKey].value.steam_rank===10);
test("same best refreshes the observed Steam rank",backup(240000,12).status==="saved" && playerStorage[backupKey].value.steam_rank===12);
test("new best replaces backup",backup(420000,2,"C1M4_ATRIUM").status==="saved" && playerStorage[backupKey].value.score_ms===420000);
test("unranked raw match result is rejected",denied(function(){backup(420000,0);}));
test("invalid map cannot select a storage path",denied(function(){backup(420000,2,"../other");}));
test("another account cannot submit a backup",denied(function(){rpcSubmitSurvivalScore(playerCtx,null,nk,{map:"c1m4_atrium",score:420000,steam_rank:2,steam_id:"76561199999999999"});}));
var achKey="fixture-player:Achievements:ACH_FIXTURE";
function saveAch(version){return rpcSaveAchievement(playerCtx,null,nk,{id:1000,name:"ACH_FIXTURE",goal:1,count:1,achieved:true,steam_id:id,base_version:version});}
var savedAch=saveAch("*");
test("achievement is saved with a version",savedAch.status==="saved" && !!playerStorage[achKey]);
delete playerStorage[achKey];
test("delayed achievement write cannot restore an administratively deleted record",saveAch(savedAch.version).status==="stale" && !playerStorage[achKey]);
test("missing version is rejected even outside local development",saveAch(undefined).status==="stale" && !playerStorage[achKey]);
test("anonymous online progression denied",denied(function(){requireUnsanctionedPlayer({},nk,id);}));
test("active feed denies player session",denied(function(){rpcAnticheatListActive({userId:"fixture-player",env:ctx.env},null,nk,{proof:"fixture-only"});}));
test("active feed empty initially",rpcAnticheatListActive(ctx,null,nk,{proof:"fixture-only"}).sanctions.length===0);
test("self status requires authentication",denied(function(){rpcAnticheatMyStatus({},null,nk,{});}));
test("self status ignores claimed third-party identity",rpcAnticheatMyStatus({userId:"fixture-player"},null,nk,{steam_id:"76561199999999999"}).status==="clear");
test("player session denied",denied(function(){rpcAnticheatConfirm({userId:"player",env:ctx.env},null,nk,req(1));}));
test("wrong proof denied",denied(function(){var p=req(1);p.proof="other-secret";rpcAnticheatConfirm(ctx,null,nk,p);}));
test("invalid id denied",denied(function(){var p=req(1);p.steam_id="123";rpcAnticheatCheck(ctx,null,nk,p);}));
test("unknown reason denied",denied(function(){confirm(1,"arbitrary");}));
conflict=true;var first=confirm(1);
test("first suspension and CAS retry",first.status==="suspended"&&first.minutes===60&&db[id].value.strikes===1);
test("temporary sanction denies online progression",denied(onlineProgressAllowed));
test("all three actual progression RPCs reject temporary sanction",blockedProgressRPCs());
test("active feed reports suspension",rpcAnticheatListActive(ctx,null,nk,{proof:"fixture-only"}).sanctions[0].steam_id===id);
test("same request idempotent",confirm(1).minutes===60&&db[id].value.strikes===1);
test("no additional strike while active",confirm(2).minutes===60&&db[id].value.strikes===1);
clock+=3599999;test("remaining rounded up",check().minutes===1);
clock+=1;test("automatic expiry",check().status==="clear");
test("expiry restores online progression",onlineProgressAllowed());
test("expired sanctions excluded from active feed",rpcAnticheatListActive(ctx,null,nk,{proof:"fixture-only"}).sanctions.length===0);
test("expired request cannot replay",confirm(1).status==="clear"&&db[id].value.strikes===1);
test("second confirmed violation",confirm(2).minutes===1440&&db[id].value.strikes===2);
clock+=1440*60000;test("second automatic expiry",check().status==="clear");
test("third confirmed violation",confirm(3).minutes===10080&&db[id].value.strikes===3);
clock+=10080*60000;test("third automatic expiry",check().status==="clear");
test("fourth confirmed violation permanent",confirm(4).status==="permanent"&&db[id].value.strikes===4);
test("permanent sanction denies online progression",denied(onlineProgressAllowed));
test("all three actual progression RPCs reject permanent sanction",blockedProgressRPCs());
test("active feed reports permanent sanction",rpcAnticheatListActive(ctx,null,nk,{proof:"fixture-only"}).sanctions[0].permanent===true);
test("own status sees permanent sanction",rpcAnticheatMyStatus({userId:"fixture-player"},null,nk,{}).status==="permanent");
clock+=365*24*60*60000;test("permanent does not expire",check().status==="permanent");
test("history retained",db[id].value.history.length===4&&db[id].value.history[0].strike===1);
test("revocation",rpcAnticheatRevoke(ctx,null,nk,req(0)).status==="clear"&&check().status==="clear");
test("revocation restores online progression",onlineProgressAllowed());
test("revocation preserves history",db[id].value.revoked&&db[id].value.strikes===4);
test("revoked request cannot replay",confirm(4).status==="clear");
// A moderator removing the system-owned Storage object clears the current
// policy and its history. No production account is touched by this fixture.
delete db[id];
test("deleted permanent storage record clears access",check().status==="clear");
test("deleted record excluded from feed",rpcAnticheatListActive(ctx,null,nk,{proof:"fixture-only"}).sanctions.length===0);
test("deleted record clears own status",rpcAnticheatMyStatus({userId:"fixture-player"},null,nk,{}).status==="clear");
test("new sanction after full deletion starts at first strike",confirm(5).minutes===60&&db[id].value.strikes===1);
delete db[id];
test("local self-test denied outside development",denied(function(){rpcAnticheatLocalTest(ctx,null,nk,req(0));}));
var localCtx={env:{ANTICHEAT_SERVER_KEY:"fixture-only",LOCAL_PROFILE_KEY:"local-fixture"},clientIp:"127.0.0.1"};
test("local self-test suspends without a strike",rpcAnticheatLocalTest(localCtx,null,nk,req(0)).minutes===60&&db[id].value.test_only&&db[id].value.strikes===0);
test("local self-test preserves existing record",denied(function(){rpcAnticheatLocalTest(localCtx,null,nk,req(0));}));
clock+=3600000;
test("test sanction expires automatically",check().status==="clear");
test("test does not increase real strike count",confirm(6).minutes===60&&db[id].value.strikes===1);
WScript.Echo("Checks: "+count+", failed: "+failed);
WScript.Quit(failed?1:0);
'''
with tempfile.TemporaryDirectory(prefix="ncz_policy_") as tmp:
    path = pathlib.Path(tmp) / "policy.js"
    path.write_text(source + "\n" + fixture, encoding="utf-16")
    result = subprocess.run(["cscript.exe", "//Nologo", "//E:JScript", str(path)],
                            capture_output=True, text=True, errors="replace", timeout=20)
    print(result.stdout)
    if result.stderr:
        print(result.stderr)
    raise SystemExit(result.returncode)
