// SurvivorGivePillsToFriend.cpp	
// Move to a friend and give them some pain pills
// Author: Michael Booth, January 2007

#include "cbase.h"
#include "weapons/terrorweapon.h"

#include "survivorbot/survivorbot.h"
#include "survivorbot/survivorbehavior/survivorgivepillstofriend.h"
#include "survivorbot/survivorbehavior/combatbehavior/survivorattack.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


/**
 * NOTE: We don't want to have an Attack sub-behavior, as it will fight with
 * wanting to equip a weapon and we want to equip pills
 */

//-----------------------------------------------------------------------------------------------------------------
SurvivorGivePillsToFriend::SurvivorGivePillsToFriend( CTerrorPlayer *teammate ) : SurvivorUseObject( teammate )
{
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorGivePillsToFriend::Update( SurvivorBot *me, float interval )
{
	if ( !me || !me->IsAlive() || me->IsIncapacitated() || me->IsDominatedBySpecialInfected() )
		return Done( "Cannot give medication right now" );

	CTerrorPlayer *buddy = (CTerrorPlayer *)m_object.Get();

	if ( !buddy || !buddy->IsAlive() )
	{
		return Done( "Friend is dead and/or gone" );
	}

	// Match the original 1000-unit travel budget used when selecting a patient.
	if ( !me->IsRangeLessThan( buddy, 1000.0f ) ||
		 me->GetTeamSituation().HasNearbyPinnedFriend( 400.0f ) )
		return Done( "Medication recipient too far away or a teammate needs rescue" );

	CBaseCombatWeapon *pPillSlotWeapon = me->Weapon_GetSlot( WEAPON_SLOT_PAINPILLS );

	CTerrorWeapon *pPills = ToTerrorWeapon( pPillSlotWeapon );

	if ( !pPills )
	{
		return Done( "Our Pills/adrenaline we are trying to give away have vanished" );
	}

	// does friend still need this item
	if ( buddy->Weapon_GetSlot( WEAPON_SLOT_PAINPILLS ) )
	{
		return Done( "Our friend already has a pills slot item" );
	}

	if ( buddy->Weapon_GetSlot( WEAPON_SLOT_CARRIED_PROP ) )
	{
		return Done( "Our friend is carrying a prop and we don't want him to drop it" );
	}

	if ( buddy->IsInCombat() )
	{
		return Done( "Our friend is in combat" );
	}

	if ( buddy->IsIncapacitated() || 
		 buddy->IsDominatedBySpecialInfected() || 
		 // Hayasaka890
		 buddy->IsIT() ||
		 buddy->GetTimeSinceAttackedByEnemy() < 3.0f )
	{
		return Done( "My patient is at the mercy of the infected" );
	}

	if ( buddy->GetHealth() + buddy->GetHealthBuffer() > 70 )
	{
		return Done( "My patient has been healed" );
	}

	if ( buddy->IsActionBeingPerformedOnMe( USE_ACTION_HEALING ) || buddy->IsPerformingActionOnSelf( USE_ACTION_HEALING ) )
	{
		return Done( "My patient is being healed by someone else" );
	}

	CTerrorWeapon *theirWeapon = (CTerrorWeapon *)buddy->GetActiveWeapon();
	if ( theirWeapon && theirWeapon->GetCSWpnData().GetWeaponType() == WEAPONTYPE_HEALING )
	{
		return Done( "My patient is holding a healing item, presumably to use on themselves" );
	}

	// run!
	me->ReleaseWalkButton();

	// equip the item so we can give it away
	if ( me->GetActiveWeapon() != pPills )
	{
		if ( !me->Weapon_Switch( pPills ) )
			return Done( "Cannot equip medication" );
		return Continue();
	}

	return SurvivorUseObject::Update( me, interval );
}


//-----------------------------------------------------------------------------------------------------------------
/**
 * We gave our item to our friend
 */
void SurvivorGivePillsToFriend::OnStartUse( SurvivorBot *me )
{
	// remember this favor
	me->OnFavorGiven( ToTerrorPlayer( m_object.Get() ) );

	// give the item to our friend
	me->PressMeleeButton();

	BaseClass::OnStartUse( me );
}


//-----------------------------------------------------------------------------------------------------------------
void SurvivorGivePillsToFriend::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
	// Do not carry a medication-transfer input into the next weapon.
	me->ReleaseMeleeButton();
	me->EquipWeapon();

	BaseClass::OnEnd( me, nextAction );
}
