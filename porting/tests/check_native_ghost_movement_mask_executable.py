"""Verify the retail movement mask contract using both production build branches."""
from pathlib import Path
import hashlib
import struct
import subprocess
import tempfile

import pefile

ROOT = Path(__file__).resolve().parents[2]
NATIVE = Path(r'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2\left4dead2\bin\server.dll')
pe = pefile.PE(str(NATIVE))
base = pe.OPTIONAL_HEADER.ImageBase
assert struct.unpack('<I', pe.get_data(0x1068d6c4 + 17*4-base,4))[0] == 0x102d22c0
# Explicit ghost role and all six team/bot/brush base-mask branches.
for address, opcode in [(0x102d22e6,'bf00004000'),(0x102d232f,'0d0b420200'),
                        (0x102d2342,'0d0b420280'),(0x102d2350,'0d0b420100'),
                        (0x102d2366,'0d0b420202'),(0x102d2372,'0d0b420282'),
                        (0x102d2380,'0d0b420102')]:
    expected=bytes.fromhex(opcode)
    assert pe.get_data(address-base,len(expected)) == expected, hex(address)

def body(path,signature):
    src=(ROOT/path).read_text(encoding='latin1')
    start=src.index(signature); i=src.index('{',start); depth=1; end=i+1
    while depth:
        depth += (src[end]=='{')-(src[end]=='}'); end+=1
    return src[start:end]

shared=body('game/shared/terror/SharedTerrorPlayer.cpp','unsigned int TerrorPlayerSolidMask(')
movement=body('game/shared/terror/terrorgamemovement.cpp','unsigned int CTerrorGameMovement::PlayerSolidMask(')
cpp=r'''
#include <assert.h>
#include <stdio.h>
#define TEAM_SURVIVOR 2
#define TEAM_ZOMBIE 3
#define CONTENTS_TEAM1 0x800u
#define CONTENTS_TEAM2 0x1000u
struct CBasePlayer { virtual ~CBasePlayer() {} };
struct CTerrorPlayer: CBasePlayer {
 int team, index; bool ghost, bot;
 CTerrorPlayer(int t,int i,bool g,bool b):team(t),index(i),ghost(g),bot(b){}
 int GetTeamNumber() const{return team;}
 bool IsGhost() const{return ghost;}
 bool IsBot() const{return bot;}
 int entindex() const{return index;}
};
CTerrorPlayer *ToTerrorPlayer(CBasePlayer *p){return dynamic_cast<CTerrorPlayer*>(p);}
CTerrorPlayer *ToClientTerrorPlayer(CBasePlayer *p){return ToTerrorPlayer(p);}
struct Resource {bool bots[4]={false,false,true,false};bool IsFakePlayer(int i){return bots[i];}} resource,*g_PR=&resource;
struct CCSGameMovement {unsigned int PlayerSolidMask(bool,CBasePlayer*) const{return 0x12345678;}};
struct CTerrorGameMovement:CCSGameMovement {CTerrorPlayer *m_pTerrorPlayer=0;unsigned int PlayerSolidMask(bool,CBasePlayer*)const;};
SHARED
MOVEMENT
int main(){
 CTerrorGameMovement movement;
 CTerrorPlayer human(3,1,true,false),bot(3,2,true,true),survivor(2,3,false,false);
 CBasePlayer nonterror;
 movement.m_pTerrorPlayer=&human;
 assert(movement.PlayerSolidMask(false,0)==0x8242420bu);
 assert(movement.PlayerSolidMask(true,0)==0x8042420bu);
 assert(movement.PlayerSolidMask(false,&bot)==0x0242420bu);
 assert(movement.PlayerSolidMask(true,&bot)==0x0042420bu);
 assert(movement.PlayerSolidMask(false,&survivor)==0x02014a0bu);
 assert(movement.PlayerSolidMask(true,&survivor)==0x00014a0bu);
 human.ghost=false;bot.ghost=false;
 assert(movement.PlayerSolidMask(false,0)==0x8202520bu);
 assert(movement.PlayerSolidMask(true,0)==0x8002520bu);
 assert(movement.PlayerSolidMask(false,&bot)==0x0202520bu);
 assert(movement.PlayerSolidMask(true,&bot)==0x0002520bu);
 survivor.team=4;assert(movement.PlayerSolidMask(false,&survivor)==0x02014a0bu);
 survivor.ghost=true;assert(movement.PlayerSolidMask(false,&survivor)==0x0241420bu);
 assert(movement.PlayerSolidMask(false,&nonterror)==0x12345678u);
 movement.m_pTerrorPlayer=0;assert(movement.PlayerSolidMask(false,0)==0x12345678u);
 assert(movement.PlayerSolidMask(false,&human)==0x8202520bu);
 puts("PASS: native ghost clip, infected base masks, brush-only and explicit trace target");
}
'''.replace('SHARED',shared).replace('MOVEMENT',movement)
with tempfile.TemporaryDirectory(prefix='ghost_mask_') as folder:
    src=Path(folder)/'check.cpp'; src.write_text(cpp,encoding='utf-8')
    for branch in ('server','client'):
        exe=Path(folder)/(branch+'.exe')
        flags=['-DCLIENT_DLL'] if branch=='client' else []
        subprocess.run(['clang++','-std=c++17',*flags,str(src),'-o',str(exe)],check=True)
        subprocess.run([str(exe)],check=True)
print('Steam server SHA256:',hashlib.sha256(NATIVE.read_bytes()).hexdigest())
