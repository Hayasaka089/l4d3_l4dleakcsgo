"""Run a native regression matrix against functions extracted from mm_framework.cpp.

The Steam API, host and session boundaries are test doubles, not a Steam server.
The actual SDK CSteamID and production C++ function bodies are compiled by MSVC.
No game files are changed and no Steam calls are issued by this unit test.
"""
import argparse
import itertools
import json
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_SOURCE = ROOT / "matchmaking/terror/mm_framework.cpp"
VCVARS = Path(r"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat")


def extract(source, signature):
    start = source.index(signature)
    brace = source.index("{", start)
    depth = 1
    end = brace + 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


STUBS = r'''
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <unordered_map>
#include <algorithm>
#include "steam/steamclientpublic.h"
#define Q_strcmp strcmp
#define Q_stricmp _stricmp
#define Q_strncmp strncmp
#define Q_strlen strlen
#define TERROR_STEAM_LOBBY_MARKER "l4d3_lobby"
#define TERROR_STEAM_LOBBY_VERSION_KEY "l4d3_lobby_version"
#define TERROR_STEAM_LOBBY_VERSION "1"
#define Msg(...) ((void)0)
#define Assert(x) assert(x)
template<class T> T clamp(T v,T lo,T hi){return std::max(lo,std::min(v,hi));}
static const char *const kTerrorPresenceAccess="presence";
static bool p2p_available=true;
struct ConVarRef {
    ConVarRef(const char*,bool) {}
    bool IsValid(){return true;}
    bool GetBool(){return p2p_available;}
};
struct KeyValues {};
struct Session {KeyValues kv; KeyValues* GetSessionSettings(){return &kv;}};
struct User { CSteamID id; CSteamID GetSteamID(){return id;} };
struct Context { User user; User* SteamUser(){return &user;} } context;
Context* Steam(){return &context;}
struct Host {
    int connects=0;
    const char* GetModDirectory(){return "left4dead3";}
    void ConnectToServer(uint32,uint16){++connects;}
} host, *s_Host=&host;
const char* ProtectedMatchError(KeyValues*){return nullptr;}
struct ISteamMatchmaking {
    std::unordered_map<std::string,std::string> data;
    CSteamID owner,server;
    int members=0,slots=0;
    bool associated=true;
    uint32 ip=0;
    uint16 port=0;
    const char* GetLobbyData(CSteamID,const char* key){return data[key].c_str();}
    int GetNumLobbyMembers(CSteamID){return members;}
    int GetLobbyMemberLimit(CSteamID){return slots;}
    CSteamID GetLobbyOwner(CSteamID){return owner;}
    bool GetLobbyGameServer(CSteamID,uint32* i,uint16* p,CSteamID* s){*i=ip;*p=port;*s=server;return associated;}
} mm;
struct TerrorFramework {
    Session session; Session* m_Session=&session;
    CSteamID m_Lobby,m_ConnectSteamID;
    uint32 m_ConnectIP=0;
    uint16 m_ConnectPort=0;
    double m_EndpointWaitStarted=0,m_NextEndpointLog=0;
    bool online=true,member=true;
    bool Online(){return online;}
    bool IsLocalLobbyMember(CSteamID){return member;}
    ISteamMatchmaking* MM(){return &mm;}
    void CloseSession(){m_Session=nullptr;}
    void Error(const char*){}
    bool ConnectToLobbyServer();
};
'''

MAIN = r'''
static std::string token(){std::string s;std::cin>>s;return s=="~"?"":s;}
static std::string decode(std::string s){std::replace(s.begin(),s.end(),'|',' ');return s;}
int main(){
    std::string op;
    while(std::cin>>op){
        if(op=="parse"){
            auto s=decode(token()); std::cout<<LobbyFromConnectString(s.c_str()).ConvertToUint64();
        }else if(op=="compat"){
            uint64 id;std::cin>>id;mm.data.clear();
            mm.data["game/dir"]=token();mm.data[TERROR_STEAM_LOBBY_MARKER]=token();
            mm.data[TERROR_STEAM_LOBBY_VERSION_KEY]=token();mm.data["system/access"]=token();
            mm.data["game/state"]=token();mm.data["game/mode"]="coop";
            std::cout<<CompatiblePlayableLobby(&mm,CSteamID(id));
        }else if(op=="count"){
            std::cin>>mm.members>>mm.slots;mm.data.clear();
            mm.data["members/numPlayers"]=token();mm.data["members/numSlots"]=token();
            std::cout<<TerrorLobbyPlayerCount(&mm,CSteamID())<<","<<TerrorLobbySlotCount(&mm,CSteamID());
        }else if(op=="endpoint"){
            TerrorFramework f; uint64 owner,local,server;int ip,port,associated,online,member,available,repeat;
            mm.data.clear();mm.data["game/state"]=token();mm.data["options/server"]=token();
            mm.data["system/lock"]=token();mm.data["server/reservation"]=token();mm.data["server/p2p"]=token();
            std::cin>>owner>>local>>server>>ip>>port>>associated>>online>>member>>available>>repeat;
            mm.owner=CSteamID(owner);context.user.id=CSteamID(local);mm.server=CSteamID(server);
            mm.ip=ip?0x01020304:0;mm.port=port?27015:0;mm.associated=associated;
            f.online=online;f.member=member;p2p_available=available;host.connects=0;
            bool result=f.ConnectToLobbyServer();
            for(int i=1;i<repeat;++i) f.ConnectToLobbyServer();
            std::cout<<result<<","<<host.connects;
        }else return 2;
        std::cout<<"\n";
    }
}
'''


def matrix():
    def row(group, fields, expected):
        return {"group": group, "input": " ".join(str(x) if x != "" else "~" for x in fields), "expected": str(expected)}
    lobby = (1 << 56) | (8 << 52) | (0x40000 << 32) | 123
    owner = (1 << 56) | (1 << 52) | (1 << 32) | 42
    local = owner + 1
    game_server = (1 << 56) | (3 << 52) | 99
    for account in range(1, 33):
        ident = lobby - 123 + account
        yield row("invite_parser", ["parse", f"+connect_lobby|{ident}"], ident)
    for s in ["", "connect_lobby", "+connect_lobby", "+connect_lobby|", "+connect_lobby|-1",
              "+connect_lobby|0", f"+connect_lobby|{owner}", f"+connect_lobby|{game_server}",
              f"+connect_lobby|{lobby}|", f"+connect_lobby|{lobby};quit", f"+connect_lobby|+{lobby}",
              "+connect_lobby|18446744073709551616", "+connect_lobby|999999999999999999999",
              f"+connect_lobby|{lobby}a", f"+connect_lobby||{lobby}", f"+connect_lobby|{lobby-123}"]:
        yield row("invite_parser", ["parse", s], 0)
    for directory, marker, version, access, state in itertools.product(
        ["left4dead3", "LEFT4DEAD3", "other", ""], ["1", "0", ""], ["1", "2", ""],
        ["public", "friends", "private", "presence", "bogus", ""], ["lobby", "game", "", "bogus"]):
        ok = directory.lower()=="left4dead3" and marker=="1" and version=="1" and access in ("public","friends","private") and state in ("lobby","game")
        yield row("metadata", ["compat", lobby,directory,marker,version,access,state], int(ok))
    for members, slots, reported, capacity in itertools.product(
        [0,1,4,8], [0,4,8], ["", "0", "2", "8", "-1", "garbage", "999999999999999999999", "2x"], ["", "4", "8", "-2", "300", "4x"]):
        parsed = int(reported) if reported.isascii() and reported.isdecimal() and int(reported)<=250 else 0
        limit = int(capacity) if capacity.isascii() and capacity.isdecimal() and int(capacity)<=250 else 0
        yield row("capacity", ["count",members,slots,reported,capacity], f"{max(members,parsed)},{slots or limit}")
    # Full Cartesian product of endpoint types, lobby phases, credentials and
    # client transport. Successful calls are repeated to test deduplication.
    for state,kind,lock,server,ip,port,reservation,advertised,available in itertools.product(
        ["lobby","game"], ["listen","dedicated"], ["","loading"], [0,owner,local+1,game_server],
        [0,1],[0,1],["","0","123","123x"],["",str(owner),str(owner)+"x"],[0,1]):
        dedicated = kind=="dedicated"
        is_individual = server in (owner,local+1)
        p2p = state=="game" and not dedicated and server==owner and advertised==str(owner)
        ready = (state=="game" or (dedicated and lock=="loading")) and (not is_individual or p2p) and ((p2p and available) or (ip and port))
        if dedicated: ready = ready and server not in (owner,local+1) and reservation=="123"
        elif reservation not in ("","0","123"): ready=False
        yield row("endpoint", ["endpoint",state,kind,lock,reservation,advertised,owner,local,server,ip,port,1,1,1,available,3], f"{int(bool(ready))},{int(bool(ready))}")
    for associated,online,member,self_owner in itertools.product([0,1],repeat=4):
        own = local if self_owner else owner
        ready=associated and online and member and not self_owner
        yield row("membership",["endpoint","game","listen","","",str(own),own,local,own,0,0,associated,online,member,1,3],f"{int(bool(ready))},{int(bool(ready))}")


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--source",type=Path,default=DEFAULT_SOURCE)
    ap.add_argument("--output",type=Path,required=True)
    args=ap.parse_args()
    source=args.source.read_text(encoding="utf-8-sig")
    signatures=["static CSteamID LobbyFromConnectString(", "static bool CompatiblePlayableLobby(",
                "static int TerrorLobbyPlayerCount(", "static int TerrorLobbySlotCount(",
                "bool TerrorFramework::ConnectToLobbyServer()"]
    optional=["static bool ParseTerrorUnsignedDecimal(", "static int ParseTerrorLobbyCount("]
    functions=[extract(source,s) for s in optional if s in source]
    functions += [extract(source,s) for s in signatures]
    # The original conversion is part of the actual Source implementation.
    conversion=extract((ROOT/"tier1/strtools.cpp").read_text(encoding="utf-8-sig",errors="replace"),"uint64 V_atoui64(")
    cases=list(matrix())
    with tempfile.TemporaryDirectory(prefix="steam_matrix_") as tmp:
        tmp=Path(tmp)
        cpp=tmp/"probe.cpp"; exe=tmp/"probe.exe"
        cpp.write_text(STUBS+conversion+"\n"+"\n".join(functions)+MAIN,encoding="utf-8")
        cmd=tmp/"compile.cmd"
        cmd.write_text(f'@call "{VCVARS}" >nul\n@cl /nologo /EHsc /std:c++17 /I"{ROOT/"public"}" "{cpp}" /Fe:"{exe}"\n',encoding="utf-8")
        build=subprocess.run(["cmd.exe","/d","/c",str(cmd)],cwd=tmp,capture_output=True,text=True,errors="replace")
        if build.returncode: raise RuntimeError(build.stdout+build.stderr)
        run=subprocess.run([str(exe)],input="\n".join(c["input"] for c in cases)+"\n",capture_output=True,text=True,check=True)
    values=run.stdout.splitlines()
    if len(values)!=len(cases): raise RuntimeError(f"Expected {len(cases)} outputs, got {len(values)}")
    groups={}
    failures=[]
    for case,actual in zip(cases,values):
        g=groups.setdefault(case["group"],{"pass":0,"fail":0})
        match=case["expected"]==actual
        g["pass" if match else "fail"]+=1
        if not match: failures.append({**case,"actual":actual})
    report={"source":str(args.source),"total":len(cases),"pass":len(cases)-len(failures),"fail":len(failures),"groups":groups,"failures":failures}
    args.output.parent.mkdir(parents=True,exist_ok=True)
    args.output.write_text(json.dumps(report,indent=2),encoding="utf-8")
    print(json.dumps({k:v for k,v in report.items() if k!="failures"},indent=2))
    print("First failures:",json.dumps(failures[:8],indent=2))
    return 1 if failures else 0


if __name__=="__main__":
    raise SystemExit(main())
