#include "tier0/platform.h"
#include "tier0/dbg.h"
#include "tier1/utlbuffer.h"
#include <string>
#include <stdio.h>
#include <time.h>
#include "steam/steamclientpublic.h"
#include "gcsdk/sharedobjectcache.h"
#include "gcsdk/protobufsharedobject.h"
#include "terror_sharedobject_test.pb.h"
#include "tier1/fmtstr.h"
using namespace GCSDK;
static int checks=0,failed=0,destroyed=0;
#define CHECK(expr) do {++checks;if(!(expr)){++failed;printf("FAIL line %d: %s\n",__LINE__,#expr);}}while(0)
class TestObject:public CProtoBufSharedObject<TerrorSharedObjectTest,9001>{public:~TestObject(){++destroyed;}};
class TestCache:public CSharedObjectCache {
public:int dirty;TestCache():dirty(0){} SOID_t GetOwner()const OVERRIDE{return SOID_t(1,76561198000000001ULL);}void MarkDirty() OVERRIDE{++dirty;}
protected:CSharedObjectTypeCache *AllocateTypeCache(int type)const OVERRIDE{return new CSharedObjectTypeCache(type);}
};
int main(){
 CSharedObject::RegisterFactory(9001,CreateSharedObjectSubclass<TestObject>,7,"TestObject","BuildTest","CreateTest","UpdateTest");
 CHECK(CSharedObject::GetTypeFlags(9001)==7);
 CHECK(std::string(CSharedObject::PchClassName(9001))=="TestObject");
 CHECK(std::string(CSharedObject::PchClassCreateNodeName(9001))=="CreateTest");
 TestObject *a=static_cast<TestObject *>(CSharedObject::Create(9001));CHECK(a!=NULL);a->Obj().set_id(4);a->Obj().set_variant("a");a->Obj().set_amount(12);a->Obj().set_text("survivor");a->Obj().add_samples(2);a->Obj().add_samples(9);
 std::string wire;CHECK(a->BAddToMessage(&wire));TestObject restored;CHECK(restored.BParseFromMessage(wire));CHECK(restored.Obj().id()==4 && restored.Obj().text()=="survivor" && restored.Obj().samples(1)==9);CHECK(a->BIsKeyEqual(restored));
 restored.Obj().set_amount(25);CHECK(a->BIsKeyEqual(restored));CHECK(a->BUpdateFromNetwork(restored));CHECK(a->Obj().amount()==25);
 TestObject higher;higher.Obj().set_id(4);higher.Obj().set_variant("b");CHECK(a->BIsKeyLess(higher));CHECK(!higher.BIsKeyLess(*a));CHECK(!a->BIsKeyEqual(higher));
 std::string destroy;CHECK(a->BAddDestroyToMessage(&destroy));TerrorSharedObjectTest key;CHECK(key.ParseFromString(destroy));CHECK(key.id()==4 && key.variant()=="a");CHECK(!key.has_amount() && !key.has_text() && key.samples_size()==0);
 CUtlBuffer buffer;CHECK(CProtoBufSharedObjectBase::SerializeToBuffer(a->Obj(),buffer));TestObject fromBuffer;CHECK(fromBuffer.BParseFromMessage(buffer));CHECK(fromBuffer.Obj().amount()==25);
 TestObject copy;copy.Copy(*a);CHECK(copy.Obj().SerializeAsString()==a->Obj().SerializeAsString());
 {
 TestCache cache;CHECK(cache.FindBaseTypeCache(9001)==NULL);CHECK(cache.AddObject(a));CHECK(cache.dirty==1);CHECK(cache.FindSharedObject(restored)==a);CHECK(!cache.AddObject(&restored));CHECK(cache.FindBaseTypeCache(9001)->GetCount()==1);
 CHECK(cache.RemoveObject(restored)==a);CHECK(cache.dirty==2);CHECK(cache.FindSharedObject(restored)==NULL);CHECK(cache.AddObjectClean(a));CHECK(cache.dirty==2);CHECK(cache.RemoveAllObjectsWithoutDeleting());CHECK(cache.FindBaseTypeCache(9001)->GetCount()==0);CHECK(cache.dirty==3);
 }
 int before=destroyed;delete a;CHECK(destroyed==before+1);
 CSteamID steam("[U:1:39734273]",k_EUniversePublic);CHECK(steam.IsValid());CHECK(steam.GetAccountID()==39734273);CSteamID rendered(steam.Render(),k_EUniversePublic);CHECK(rendered==steam);
 CSteamID invalid;CHECK(!invalid.SetFromStringStrict("[U:1:not-a-number]",k_EUniversePublic));
 char date[64],clock[32];CHECK(BGetLocalFormattedTime(1792800000,date,sizeof(date),clock,sizeof(clock)));CHECK(date[0] && clock[0]);CHECK(!BGetLocalFormattedTime(1792800000,date,0,clock,sizeof(clock)));
 printf("%s %d native shared-object, cache, SteamID and time checks\n",failed?"FAIL":"PASS",checks);return failed?1:0;
}
