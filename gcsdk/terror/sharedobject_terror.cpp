// Implementation of the native shared-object factories and cache contracts.
#include "tier0/platform.h"
#include "tier0/dbg.h"
#include "tier1/utlbuffer.h"
#include <string>
#include "gcsdk/sharedobjectcache.h"
namespace GCSDK {
CSharedObject::TVecFactories CSharedObject::sm_vecFactories;
const CSharedObject::SharedObjectInfo_t *CSharedObject::FindSharedObjectInfo(int type) {
 int i=sm_vecFactories.Find(type); return i==sm_vecFactories.InvalidIndex()?NULL:&sm_vecFactories[i];
}
void CSharedObject::RegisterFactory(int type,SOCreationFunc_t factory,uint32 flags,const char *name,const char *build,const char *create,const char *update) {
 SharedObjectInfo_t info={type,flags,factory,name,build,update,create};
 int i=sm_vecFactories.Find(type); if(i!=sm_vecFactories.InvalidIndex()) sm_vecFactories.Remove(i); sm_vecFactories.Insert(info);
}
CSharedObject *CSharedObject::Create(int type) { const SharedObjectInfo_t *info=FindSharedObjectInfo(type);return info&&info->m_pFactoryFunction?info->m_pFactoryFunction():NULL; }
uint32 CSharedObject::GetTypeFlags(int type) { const SharedObjectInfo_t *info=FindSharedObjectInfo(type);return info?info->m_unFlags:0; }
const char *CSharedObject::PchClassName(int type) { const SharedObjectInfo_t *info=FindSharedObjectInfo(type);return info?info->m_pchClassName:NULL; }
const char *CSharedObject::PchClassBuildCacheNodeName(int type) { const SharedObjectInfo_t *info=FindSharedObjectInfo(type);return info?info->m_pchBuildCacheSubNodeName:NULL; }
const char *CSharedObject::PchClassCreateNodeName(int type) { const SharedObjectInfo_t *info=FindSharedObjectInfo(type);return info?info->m_pchCreateNodeName:NULL; }
const char *CSharedObject::PchClassUpdateNodeName(int type) { const SharedObjectInfo_t *info=FindSharedObjectInfo(type);return info?info->m_pchUpdateNodeName:NULL; }
bool CSharedObject::BIsKeyEqual(const CSharedObject &rhs)const { return GetTypeID()==rhs.GetTypeID()&&!BIsKeyLess(rhs)&&!rhs.BIsKeyLess(*this); }
CSharedObjectTypeCache::CSharedObjectTypeCache(int type):m_nTypeID(type){}
CSharedObjectTypeCache::~CSharedObjectTypeCache(){m_vecObjects.PurgeAndDeleteElements();}
int CSharedObjectTypeCache::FindSharedObjectIndex(const CSharedObject &key)const {
 if(key.GetTypeID()!=m_nTypeID)return -1;
 FOR_EACH_VEC(m_vecObjects,i)if(m_vecObjects[i]->BIsKeyEqual(key))return i;return -1;
}
CSharedObject *CSharedObjectTypeCache::FindSharedObject(const CSharedObject &key){int i=FindSharedObjectIndex(key);return i<0?NULL:m_vecObjects[i];}
const CSharedObject *CSharedObjectTypeCache::FindSharedObject(const CSharedObject &key)const{int i=FindSharedObjectIndex(key);return i<0?NULL:m_vecObjects[i];}
bool CSharedObjectTypeCache::AddObject(CSharedObject *object){if(!object||object->GetTypeID()!=m_nTypeID||FindSharedObject(*object))return false;m_vecObjects.AddToTail(object);return true;}
bool CSharedObjectTypeCache::AddObjectClean(CSharedObject *object){return AddObject(object);}
CSharedObject *CSharedObjectTypeCache::RemoveObject(const CSharedObject &key){int i=FindSharedObjectIndex(key);return i<0?NULL:RemoveObjectByIndex(i);}
CSharedObject *CSharedObjectTypeCache::RemoveObjectByIndex(uint32 i){if(i>=GetCount())return NULL;CSharedObject *object=m_vecObjects[i];m_vecObjects.Remove(i);return object;}
void CSharedObjectTypeCache::RemoveAllObjectsWithoutDeleting(){m_vecObjects.RemoveAll();}
void CSharedObjectTypeCache::EnsureCapacity(uint32 count){m_vecObjects.EnsureCapacity(count);}
void CSharedObjectTypeCache::Dump()const{FOR_EACH_VEC(m_vecObjects,i)m_vecObjects[i]->Dump();}
CSharedObjectCache::CSharedObjectCache():m_ulVersion(0){}
CSharedObjectCache::~CSharedObjectCache(){m_CacheObjects.PurgeAndDeleteElements();}
const CSharedObjectTypeCache *CSharedObjectCache::FindBaseTypeCache(int type)const{FOR_EACH_VEC(m_CacheObjects,i)if(m_CacheObjects[i]->GetTypeID()==type)return m_CacheObjects[i];return NULL;}
CSharedObjectTypeCache *CSharedObjectCache::FindBaseTypeCache(int type){return const_cast<CSharedObjectTypeCache *>(static_cast<const CSharedObjectCache *>(this)->FindBaseTypeCache(type));}
CSharedObjectTypeCache *CSharedObjectCache::CreateBaseTypeCache(int type){CSharedObjectTypeCache *cache=FindBaseTypeCache(type);if(!cache){cache=AllocateTypeCache(type);if(cache)m_CacheObjects.AddToTail(cache);}return cache;}
bool CSharedObjectCache::AddObject(CSharedObject *object){if(!object)return false;CSharedObjectTypeCache *cache=CreateBaseTypeCache(object->GetTypeID());if(!cache||!cache->AddObject(object))return false;MarkDirty();return true;}
bool CSharedObjectCache::AddObjectClean(CSharedObject *object){if(!object)return false;CSharedObjectTypeCache *cache=CreateBaseTypeCache(object->GetTypeID());return cache&&cache->AddObjectClean(object);}
CSharedObject *CSharedObjectCache::RemoveObject(const CSharedObject &key){CSharedObjectTypeCache *cache=FindBaseTypeCache(key.GetTypeID());CSharedObject *object=cache?cache->RemoveObject(key):NULL;if(object)MarkDirty();return object;}
bool CSharedObjectCache::RemoveAllObjectsWithoutDeleting(){bool changed=false;FOR_EACH_VEC(m_CacheObjects,i){changed|=m_CacheObjects[i]->GetCount()!=0;m_CacheObjects[i]->RemoveAllObjectsWithoutDeleting();}if(changed)MarkDirty();return changed;}
CSharedObject *CSharedObjectCache::FindSharedObject(const CSharedObject &key){CSharedObjectTypeCache *cache=FindBaseTypeCache(key.GetTypeID());return cache?cache->FindSharedObject(key):NULL;}
const CSharedObject *CSharedObjectCache::FindSharedObject(const CSharedObject &key)const{const CSharedObjectTypeCache *cache=FindBaseTypeCache(key.GetTypeID());return cache?cache->FindSharedObject(key):NULL;}
void CSharedObjectCache::Dump()const{FOR_EACH_VEC(m_CacheObjects,i)m_CacheObjects[i]->Dump();}
} // GCSDK
