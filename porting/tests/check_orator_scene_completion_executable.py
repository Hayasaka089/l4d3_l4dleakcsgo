"""Exercise the actual scene completion callback and postponed response dispatch."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
scene = (ROOT / 'game/server/sceneentity.cpp').read_text(encoding='utf-8', errors='replace')
follow = (ROOT / 'game/server/ai_expresserfollowup.cpp').read_text(encoding='utf-8', errors='replace')

def block(s, start):
    pos = s.index('{', start)
    depth, end = 1, pos + 1
    while depth:
        depth += (s[end] == '{') - (s[end] == '}')
        end += 1
    return s[start:end]

actor = scene.index('CBaseFlex *pFlex =  FindNamedActor( 0 ) ;', scene.index('void CSceneEntity::OnSceneFinished('))
callback = block(scene, scene.rindex('{', 0, actor))
dispatch = block(follow, follow.index('void CAI_ExpresserWithFollowup::SpeakDispatchFollowup('))
finished = block(follow, follow.index('void CAI_ExpresserWithFollowup::OnSpeechFinished()'))
cpp = r'''
#include <assert.h>
#include <stdio.h>
#include <stddef.h>
#define TERROR
struct CBaseEntity { virtual ~CBaseEntity(){} };
struct CBaseFlex:CBaseEntity {};
enum { kDRT_SPECIFIC=1,kDRT_ALL=2,kDRT_MAX=3 };
struct AIConcept_t { AIConcept_t(const char*){} void SetScriptedSpeech(bool){} };
struct AI_ResponseFollowup { const char* followup_concept="reply";const char* followup_contexts="";float followup_delay=0.01f;bool IsValid(){return true;} };
struct Target { int m_iTargetType=kDRT_MAX;struct Handle { CBaseEntity* ptr=nullptr;CBaseEntity* Get(){return ptr;} }m_hHandle;bool IsValid(){return m_iTargetType!=kDRT_MAX;} };
struct CAI_Expresser { int notifications=0;virtual void OnSpeechFinished(){++notifications;} };
struct CAI_ExpresserWithFollowup:CAI_Expresser {
 AI_ResponseFollowup* m_pPostponedFollowup=nullptr; Target m_followupTarget;bool m_bPostponedFollowupScripted=true;int dispatched=0;
 CBaseEntity* GetOuter(){return nullptr;}
 void DispatchComeback(CBaseEntity*,CBaseEntity*,AI_ResponseFollowup&,AIConcept_t&){++dispatched;}
 void DispatchFollowupThroughQueue(AIConcept_t&,const char*,Target&,float,CBaseEntity*){++dispatched;}
 void SpeakDispatchFollowup(AI_ResponseFollowup&);void OnSpeechFinished() override;
};
struct CBaseMultiplayerPlayer:CBaseFlex { CAI_Expresser exp;CAI_Expresser* GetExpresser(){return &exp;} };
struct CAI_BaseActor:CBaseFlex { CAI_Expresser exp;CAI_Expresser* GetExpresser(){return &exp;} };
CAI_BaseActor* ToBaseActor(CBaseFlex* f){return dynamic_cast<CAI_BaseActor*>(f);}
struct CFlexExpresser:CBaseFlex { CAI_ExpresserWithFollowup exp;bool enabled=true;static CFlexExpresser* AsFlexExpresser(CBaseFlex* f){return dynamic_cast<CFlexExpresser*>(f);} CAI_Expresser* GetExpresser(){return enabled?&exp:nullptr;} };
struct Scene { CBaseFlex* actor=nullptr;CBaseFlex* FindNamedActor(int i){assert(i==0);return actor;}void Complete(); };
''' + dispatch + '\n' + finished + '\nvoid Scene::Complete()' + callback + r'''
int main(){
 Scene s;CFlexExpresser orator; AI_ResponseFollowup reply;
 s.actor=&orator;orator.exp.m_pPostponedFollowup=&reply;orator.exp.m_followupTarget.m_iTargetType=kDRT_ALL;
 s.Complete();assert(orator.exp.dispatched==1&&orator.exp.m_pPostponedFollowup==nullptr);
 s.Complete();assert(orator.exp.dispatched==1);
 orator.enabled=false;s.Complete();assert(orator.exp.dispatched==1);
 CBaseMultiplayerPlayer player;s.actor=&player;s.Complete();assert(player.exp.notifications==1);
 CAI_BaseActor npc;s.actor=&npc;s.Complete();assert(npc.exp.notifications==1);
 CBaseFlex unrelated;s.actor=&unrelated;s.Complete();s.actor=nullptr;s.Complete();
 puts("PASS: orator postponed followup dispatched once, existing player/NPC callbacks preserved");
}
'''
with tempfile.TemporaryDirectory(prefix='orator_completion_') as directory:
    path = Path(directory) / 'test.cpp'
    exe = path.with_suffix('.exe')
    path.write_text(cpp, encoding='utf-8')
    subprocess.run(['clang++', '-std=c++17', str(path), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
