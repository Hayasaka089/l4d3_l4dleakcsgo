// SIWI public API. Definitions are scoped to the current server VM.
SIWI <- {
    Definitions = {},
    Categories = {}
};

function SIWI::LinkEntityToClass(classname, category, callbacks = null, options = null)
{
    if (typeof classname != "string" || typeof category != "string")
        return false;
    if (callbacks != null && typeof callbacks != "table")
        return false;
    if (classname in Definitions)
        return false;
    if (options != null && typeof options != "table")
        return false;
    local claw = options != null && "Claw" in options ? options.Claw : "";
    if (typeof claw != "string")
        return false;
    if (!__SIWI_RegisterEntity(classname, category, claw))
        return false;
    Definitions[classname] <- callbacks == null ? {} : callbacks;
    Categories[classname] <- category;
    return true;
}

function SIWI::IsRegistered(classname)
{
    return classname in Definitions;
}

function SIWI::Spawn(classname, keyvalues)
{
    if (!(classname in Definitions) || Categories[classname] == "infected" || typeof keyvalues != "table")
        return null;
    return SpawnEntityFromTable(classname, keyvalues);
}

function SIWI::SpawnInfected(classname, position)
{
    return __SIWI_SpawnInfected(classname, position);
}

function SIWI::SelectInfected(player, classname)
{
    return __SIWI_SelectInfected(player, classname);
}
function SIWI::RegisterClaw(classname, callbacks = null)
{
    return LinkEntityToClass(classname, "claw", callbacks);
}
function SIWI::RegisterInfected(classname, options, callbacks = null)
{
    return LinkEntityToClass(classname, "infected", callbacks, options);
}
function SIWI::RegisterNPC(classname, callbacks = null)
{
    return LinkEntityToClass(classname, "npc", callbacks);
}
function SIWI::SelectAbility(player, id) { return __SIWI_SelectPower(player, id); }
function SIWI::GetInfectedName(player) { return __SIWI_InfectedName(player); }
function SIWI::GetInfectedPortrait(player) { return __SIWI_InfectedPortrait(player); }
function SIWI::CancelAbility(actor) { return __SIWI_CancelNPCPower(actor) || __SIWI_CancelPower(actor); }

function SIWI::Stop(bot) { return __SIWI_Stop(bot); }
function SIWI::SetAutoTarget(bot, enabled) { return __SIWI_AutoTarget(bot, enabled); }
function SIWI::SetSpeed(bot, speed) { return __SIWI_SetSpeed(bot, speed); }
function SIWI::GetThreat(bot) { return __SIWI_Threat(bot); }
function SIWI::CanSee(bot, target, useFOV = true) { return __SIWI_CanSee(bot, target, useFOV); }
function SIWI::Jump(bot) { return __SIWI_Jump(bot); }
function SIWI::Face(bot, position) { return __SIWI_Face(bot, position); }
function SIWI::IsOnGround(bot) { return __SIWI_OnGround(bot); }
function SIWI::PlaySequence(bot, sequence, duration) { return __SIWI_PlaySequence(bot, sequence, duration); }
function SIWI::SetFOV(bot, degrees) { return __SIWI_SetFOV(bot, degrees); }
function SIWI::ClosestRecognized(bot, team) { return __SIWI_ClosestRecognized(bot, team); }
function SIWI::RecognizedCount(bot, team, range = -1.0) { return __SIWI_RecognizedCount(bot, team, range); }
function SIWI::AimAt(bot, position, duration = 0.5) { return __SIWI_AimAt(bot, position, duration); }
function SIWI::IsStuck(bot) { return __SIWI_IsStuck(bot); }
function SIWI::GetVelocity(bot) { return __SIWI_Velocity(bot); }

function SIWI::MoveTo(bot, position)
{
    return __SIWI_MoveTo(bot, position);
}

function SIWI::SetTarget(bot, target)
{
    return __SIWI_SetTarget(bot, target);
}

function SIWI::UseAbility(bot, ability, target = null)
{
    if (__SIWI_InfectedName(bot) != "")
        return __SIWI_ActivatePower(bot, ability, target);
    return __SIWI_UseAbility(bot, ability, target);
}

function SIWI::GetAbilityCooldown(bot, ability)
{
    if (__SIWI_InfectedName(bot) != "")
        return __SIWI_PowerCooldown(bot, ability);
    return __SIWI_AbilityCooldown(bot, ability);
}

function __SIWI_Dispatch(classname, eventName, weapon, owner, subject, position)
{
    if (!(classname in SIWI.Definitions))
        return;
    local callbacks = SIWI.Definitions[classname];
    local handler = eventName;
    local abilityId = null;
    if (eventName.find("OnAbility") == 0 || eventName.find("OnCapture") == 0)
    {
        local separator = eventName.find("_");
        if (separator != null)
        {
            abilityId = eventName.slice(separator + 1);
            if (!(handler in callbacks))
                handler = eventName.slice(0, separator);
        }
    }
    if (!(handler in callbacks) || typeof callbacks[handler] != "function")
        return;
    local data = {
        classname = classname,
        event = eventName,
        ability = abilityId,
        weapon = weapon,
        owner = owner,
        actor = owner,
        subject = subject,
        position = position
    };
    try
    {
        callbacks[handler](data);
    }
    catch (error)
    {
        printl("[SIWI] " + classname + "." + eventName + ": " + error);
    }
}
