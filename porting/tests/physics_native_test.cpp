#include "vphysics_interface.h"
#include "vphysics/virtualmesh.h"
#include "vcollide_parse.h"
#include "vphysics/collision_set.h"
#include "tier0/dbg.h"
#include "mathlib/mathlib.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
static int failures=0, assertions=0;
class TestLogger : public ILoggingListener, public ILoggingResponsePolicy {
public:
    void Log(const LoggingContext_t *context,const tchar *message) {
        fputs(message,stderr);
        if(context->m_Severity==LS_ASSERT || context->m_Severity==LS_ERROR) ++assertions;
    }
    LoggingResponse_t OnLog(const LoggingContext_t *context) { return context->m_Severity==LS_ERROR?LR_ABORT:LR_CONTINUE; }
};
static TestLogger logger;
static void Check(bool passed,const char *label) {
    printf("%s: %s\n",passed?"PASS":"FAIL",label);fflush(stdout);
    if(!passed) ++failures;
}
class TestVirtualFloor : public IVirtualMeshEvent {
public:
 Vector verts[4]={Vector(-128,-128,0),Vector(128,-128,0),Vector(128,128,0),Vector(-128,128,0)};
 void GetVirtualMesh(void *,virtualmeshlist_t *list) OVERRIDE {memset(list,0,sizeof(*list));list->pVerts=verts;list->vertexCount=4;list->triangleCount=2;list->indexCount=6;unsigned short indices[6]={0,1,2,0,2,3};memcpy(list->indices,indices,sizeof(indices));}
 void GetWorldspaceBounds(void *,Vector *mins,Vector *maxs) OVERRIDE {*mins=Vector(-128,-128,-1);*maxs=Vector(128,128,1);}
 void GetTrianglesInSphere(void *,const Vector &,float,virtualmeshtrianglelist_t *list) OVERRIDE {list->triangleCount=2;list->triangleIndices[0]=0;list->triangleIndices[1]=1;}
};
int main(int argc,char **argv) {
    if(argc!=2) return 2;
    LoggingSystem_RegisterLoggingListener(&logger);
    LoggingSystem_SetLoggingResponsePolicy(&logger);
    SetAssertDialogDisabled(true);
    MathLib_Init();
    SetDllDirectoryA(argv[1]);
    char path[4096];snprintf(path,sizeof(path),"%s/vphysics.dll",argv[1]);
    HMODULE library=LoadLibraryA(path);
    if(!library){printf("LoadLibrary failed %lu\n",GetLastError());return 3;}
    CreateInterfaceFn factory=(CreateInterfaceFn)GetProcAddress(library,"CreateInterface");
    if(!factory) return 4;
    IPhysics *physics=(IPhysics*)factory(VPHYSICS_INTERFACE_VERSION,NULL);
    IPhysicsCollision *collision=(IPhysicsCollision*)factory("VPhysicsCollision007",NULL);
    IPhysicsSurfaceProps *surfaces=(IPhysicsSurfaceProps*)factory(VPHYSICS_SURFACEPROPS_INTERFACE_VERSION,NULL);
    Check(physics && collision && surfaces,"current CSGO physics interfaces");
    if(!physics || !collision || !surfaces) return 5;
    Check(factory("TerrorUnknownInterface",NULL)==NULL,"unknown interface rejected");
    surfaces->ParseSurfaceData("terror_native_test","default { density 2400 friction 0.8 elasticity 0.1 stepleft Generic.Left stepright Generic.Right } test { base default walkleft Walk.Left runleft Run.Left }");
    int material=surfaces->GetSurfaceIndex("test");
    Check(material>=0,"surface parser");
    surfacedata_t *surface=surfaces->GetSurfaceData(material);
    printf("Surface %d name=%s walk=%s run=%s indices=%u,%u\n",material,surfaces->GetPropName(material),surfaces->GetString(surface->sounds.walkStepLeft),surfaces->GetString(surface->sounds.runStepLeft),surface->sounds.walkStepLeft,surface->sounds.runStepLeft);
    Check(surface && !stricmp(surfaces->GetString(surface->sounds.walkStepLeft),"Walk.Left") && !stricmp(surfaces->GetString(surface->sounds.runStepLeft),"Run.Left"),"separate walk/run surface sounds");
    Check(surfaces->GetMaterialIndexDataOps()!=NULL,"material save/restore operator");
    IPhysicsCollisionSet *set=physics->FindOrCreateCollisionSet(54321,4);
    ragdollcollisionrules_t rules;rules.Defaults(physics,set);
    IVPhysicsKeyParser *parser=collision->VPhysicsKeyParserCreate("collisionrules { collisionpair \"0,1\" } animatedfriction { animfrictionmin 2 animfrictionmax 8 animfrictiontimein 0.25 animfrictiontimeout 0.5 animfrictiontimehold 1 }");
    parser->ParseCollisionRules(&rules,NULL);
    Check(set->ShouldCollide(0,1) && !set->ShouldCollide(0,2),"parsed ragdoll collision pairs");
    ragdollanimatedfriction_t friction;
    parser->ParseRagdollAnimatedFriction(&friction,NULL);
    Check(friction.minFriction==2 && friction.maxFriction==8 && friction.timeIn==0.25f && friction.timeOut==0.5f && friction.timeHold==1 && parser->Finished(),"ragdoll animated friction and block progression");
    collision->VPhysicsKeyParserDestroy(parser);
    vcollide_t data={};unsigned char *user=(unsigned char*)collision->VCollideAllocUserData(&data,128);
    Check(user && user[0]==0 && user[127]==0,"owned collision userdata");
    collision->VCollideFreeUserData(&data);Check(data.pUserData==NULL,"collision userdata release");
    IPhysicsEnvironment *env=physics->CreateEnvironment();
    env->SetSimulationTimestep(1.0f/64.0f);env->SetGravity(Vector(0,0,-600));
    objectparams_t params={};params.mass=10;params.inertia=1;params.damping=0;params.rotdamping=0;params.rotInertiaLimit=0.05f;params.pName="native_test";params.enableCollisions=true;
    CPhysCollide *groundModel=collision->BBoxToCollide(Vector(-128,-128,-16),Vector(128,128,0));
    Check(collision->CollideGetRadius(groundModel)>100,"collision bounding radius");
    IPhysicsObject *ground=env->CreatePolyObjectStatic(groundModel,material,Vector(0,0,0),QAngle(0,0,0),&params);
    IPhysicsObject *sphere=env->CreateSphereObject(2,material,Vector(0,0,64),QAngle(0,0,0),&params,false);
    if(!ground || !sphere) return 6;
    sphere->Wake();
    for(int i=0;i<128;++i)env->Simulate(1.0f/64.0f);
    Vector pos;QAngle angle;sphere->GetPosition(&pos,&angle);
    printf("Drop result z=%f\n",pos.z);
    Check(pos.z>0.5f && pos.z<5,"gravity and ground collision");
    sphere->SetSphereRadius(3);Check(fabs(sphere->GetSphereRadius()-3)<0.001,"sphere radius update");
    env->SetAlternateGravity(Vector(0,0,300));Vector alternate;env->GetAlternateGravity(&alternate);
    Check(alternate.z==300,"alternate gravity state");
    Vector zero(0,0,0);sphere->SetPosition(Vector(0,0,64),QAngle(0,0,0),true);sphere->SetVelocityInstantaneous(&zero,&zero);sphere->SetUseAlternateGravity(true);sphere->Wake();
    for(int i=0;i<32;++i)env->Simulate(1.0f/64.0f);
    sphere->GetPosition(&pos,&angle);Check(pos.z>70,"alternate gravity drives actual simulation");
    sphere->SetUseAlternateGravity(false);
    env->SetPredicted(true);env->SetPredictionCommandNum(100);env->Simulate(1.0f/64.0f);
    Vector saved;sphere->GetPosition(&saved,&angle);
    sphere->SetPosition(Vector(1000,1000,1000),angle,true);env->RestorePredictedSimulation();sphere->GetPosition(&pos,&angle);
    Check((pos-saved).Length()<0.001,"prediction restores command snapshot");
    IPredictedPhysicsObject *predicted=sphere->GetPredictedInterface();Check(predicted!=NULL,"predicted object interface");
    predicted->SetErrorDelta_Position(Vector(3,0,0));env->RestorePredictedSimulation();sphere->GetPosition(&pos,&angle);
    Check(fabs(pos.x-saved.x-3)<0.001,"prediction applies server correction");
    env->DoneReferencingPreviousCommands(100);env->SetPredicted(false);
    Check(sphere->GetPredictedInterface()==NULL,"prediction capability disabled");
    env->DestroyObject(sphere);env->DestroyObject(ground);env->CleanupDeleteList();
    physics->DestroyEnvironment(env);collision->DestroyCollide(groundModel);physics->DestroyAllCollisionSets();
    TestVirtualFloor floorData;
    virtualmeshparams_t virtualParams={&floorData,NULL,true};
    CPhysCollide *floorMesh=collision->CreateVirtualMesh(virtualParams);
    Check(floorMesh!=NULL,"virtual terrain collision created");
    IPhysicsEnvironment *terrainEnv=physics->CreateEnvironment();terrainEnv->SetGravity(Vector(0,0,-600));terrainEnv->SetSimulationTimestep(1.0f/64.0f);
    IPhysicsObject *terrain=terrainEnv->CreatePolyObjectStatic(floorMesh,material,Vector(0,0,0),QAngle(0,0,0),&params);
    IPhysicsObject *ball=terrainEnv->CreateSphereObject(2,material,Vector(0,0,20),QAngle(0,0,0),&params,false);ball->Wake();
    for(int repeat=0;repeat<5;++repeat){for(int tick=0;tick<96;++tick)terrainEnv->Simulate(1.0f/64.0f);ball->GetPosition(&pos,&angle);Check(pos.z>0 && pos.z<5,"virtual terrain contact survives simulation");ball->SetPosition(Vector(0,0,20),QAngle(0,0,0),true);ball->Wake();}
    terrainEnv->DestroyObject(ball);terrainEnv->DestroyObject(terrain);terrainEnv->CleanupDeleteList();physics->DestroyEnvironment(terrainEnv);collision->DestroyCollide(floorMesh);
    Check(assertions==0,"no native assertions");
    printf("RESULT: failures=%d assertions=%d\n",failures,assertions);fflush(stdout);
    return failures?1:0;
}
