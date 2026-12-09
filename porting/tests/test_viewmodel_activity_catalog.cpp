#include "../../game/shared/ai_activity.h"
#ifdef TERROR
enum { CatalogCount = 0
#define TERROR_VM_ACTIVITY(name) + 1
#include "../../game/shared/terror/TerrorViewModelActivities.inc"
#undef TERROR_VM_ACTIVITY
};
static_assert(CatalogCount == 174, "all audited L4D activities must be shared");
static_assert(ACT_VM_CANCEL == ACT_JOCKEY_POUNCE + 1, "append activities without changing existing identifiers");
static_assert(ACT_VM_PRIMARYATTACK_LAYER < LAST_SHARED_ACTIVITY, "right pistol layer must be shared");
static_assert(ACT_VM_SECONDARYATTACK_LAYER < LAST_SHARED_ACTIVITY, "left pistol layer must be shared");
#else
static_assert(ACT_RESET == 0, "native CS activity origin unchanged");
#endif
