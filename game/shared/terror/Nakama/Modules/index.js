// L4D3 Nakama JavaScript runtime entrypoint. Keep RPC handlers as named
// top-level functions: Nakama extracts these function references at startup.
var ACHIEVEMENTS = {
    "1000": {
        "name": "ACH_HONK_A_CLOWNS_NOSE",
        "goal": 10
    },
    "1001": {
        "name": "ACH_INCENDIARY_CLOWN_POSSE",
        "goal": 1
    },
    "1002": {
        "name": "ACH_MELEE_A_CHARGER",
        "goal": 1
    },
    "1003": {
        "name": "ACH_KILL_SPITTER_FAST",
        "goal": 1
    },
    "1004": {
        "name": "ACH_FINISH_CAMPAIGN_MELEE_ONLY",
        "goal": 1
    },
    "1005": {
        "name": "ACH_KILL_EVERY_UNCOMMON_INFECTED",
        "goal": 6
    },
    "1006": {
        "name": "ACH_SAVE_PLAYER_FROM_JOCKEY_FAST",
        "goal": 1
    },
    "1009": {
        "name": "ACH_CUT_OFF_HEADS_MELEE",
        "goal": 200
    },
    "1010": {
        "name": "ACH_VS_LEAVE_SAFE_ROOM_DEFIB_TEAMMATE",
        "goal": 1
    },
    "1012": {
        "name": "ACH_BEAT_CAMPAIGNS_EXPERT_MODE",
        "goal": 5
    },
    "1013": {
        "name": "ACH_SURVIVE_EXPERT_REALISM",
        "goal": 1
    },
    "1014": {
        "name": "ACH_VS_FORM_PARTY_AND_WIN_4V4",
        "goal": 1
    },
    "1015": {
        "name": "ACH_KILL_SUBMERGED_MUDMEN",
        "goal": 10
    },
    "1016": {
        "name": "ACH_COLLECT_CEDA_VIALS",
        "goal": 10
    },
    "1017": {
        "name": "ACH_KILL_ZOMBIES_GRENADE_BLAST",
        "goal": 1
    },
    "1018": {
        "name": "ACH_IGNITE_INFECTED_FIRE_AMMO",
        "goal": 50
    },
    "1019": {
        "name": "ACH_DEPLOY_AMMO_UPGRADE",
        "goal": 1
    },
    "1020": {
        "name": "ACH_RES_SURVIVORS_WITH_DEFIB",
        "goal": 10
    },
    "1021": {
        "name": "ACH_SPEED_REVIVE_WITH_ADRENALINE",
        "goal": 10
    },
    "1022": {
        "name": "ACH_KILL_INFECTED_WITH_CHAINSAW",
        "goal": 100
    },
    "1023": {
        "name": "ACH_BILE_A_TANK",
        "goal": 1
    },
    "1024": {
        "name": "ACH_KILL_WITH_EVERY_MELEE",
        "goal": 9
    },
    "1025": {
        "name": "ACH_KILL_TANK_MELEE_ONLY",
        "goal": 1
    },
    "1026": {
        "name": "ACH_BRIDGE_TIMED_RUN",
        "goal": 1
    },
    "1027": {
        "name": "ACH_SURVIVE_MALL",
        "goal": 1
    },
    "1028": {
        "name": "ACH_SURVIVE_ROAD",
        "goal": 1
    },
    "1029": {
        "name": "ACH_SURVIVE_SWAMP",
        "goal": 1
    },
    "1030": {
        "name": "ACH_SURVIVE_TOWN",
        "goal": 1
    },
    "1031": {
        "name": "ACH_SURVIVE_BRIDGE",
        "goal": 1
    },
    "1032": {
        "name": "ACH_IMPOUND_LOT_NO_ALARMS",
        "goal": 1
    },
    "1033": {
        "name": "ACH_GNOME_RESCUE",
        "goal": 1
    },
    "1034": {
        "name": "ACH_WITCH_TOWN_NO_WITCH_KILLS",
        "goal": 1
    },
    "1035": {
        "name": "ACH_AIRLINE_FINALE_NO_DAMAGE",
        "goal": 1
    },
    "1036": {
        "name": "ACH_VS_JOCKEY_LONG_RIDE",
        "goal": 1
    },
    "1037": {
        "name": "ACH_VS_JOCKEY_TWO_PLAYERS",
        "goal": 1
    },
    "1038": {
        "name": "ACH_VS_JOCKEY_INTO_ACID",
        "goal": 1
    },
    "1039": {
        "name": "ACH_VS_SPIT_ON_ENEMY_TEAM",
        "goal": 1
    },
    "1040": {
        "name": "ACH_VS_SPIT_ON_SMOKERED_PLAYER",
        "goal": 1
    },
    "1041": {
        "name": "ACH_VS_BOWL_ENEMY_TEAM",
        "goal": 1
    },
    "1042": {
        "name": "ACH_VS_CHARGER_GROUND_SMASH",
        "goal": 1
    },
    "1043": {
        "name": "ACH_VS_CHARGER_LONG_CARRY",
        "goal": 1
    },
    "1044": {
        "name": "ACH_SURVIVAL_GET_MEDAL_MELEE_ONLY",
        "goal": 1
    },
    "1045": {
        "name": "ACH_SCAVENGE_WIN_A_GAME",
        "goal": 1
    },
    "1046": {
        "name": "ACH_SCAVENGE_COLLECT_CAN_GRIND",
        "goal": 100
    },
    "1047": {
        "name": "ACH_SCAVENGE_COLLECT_ALL_CANS",
        "goal": 1
    },
    "1048": {
        "name": "ACH_SCAVENGE_SHUT_OUT",
        "goal": 1
    },
    "1049": {
        "name": "ACH_STRONGMAN_GAME",
        "goal": 1
    },
    "1050": {
        "name": "ACH_SCAVENGE_MAKE_SURVIVOR_DROP_CAN",
        "goal": 1
    },
    "1051": {
        "name": "ACH_SCAVENGE_CAN_DROP_GRIND",
        "goal": 25
    },
    "1052": {
        "name": "ACH_STASH_WHACKER",
        "goal": 1
    },
    "1053": {
        "name": "ACH_SURVIVE_THE_PASSING",
        "goal": 1
    },
    "1054": {
        "name": "ACH_VS_CHARGE_THROUGH_CHAIRS",
        "goal": 1
    },
    "1055": {
        "name": "ACH_KILLS_WITH_M60",
        "goal": 1
    },
    "1056": {
        "name": "ACH_SCAVENGE_FALLEN_SURVIVOR",
        "goal": 10
    },
    "1057": {
        "name": "ACH_COMPLETE_CHALLENGE_MODES",
        "goal": 6
    },
    "1058": {
        "name": "ACH_HEADS_WITH_GOLF_CLUB",
        "goal": 18
    },
    "1059": {
        "name": "ACH_HEAR_BALLAD",
        "goal": 1
    },
    "1060": {
        "name": "ACH_KILL_TANK_L4D1_ONLY",
        "goal": 1
    },
    "1061": {
        "name": "ACH_OPEN_FOOT_LOCKERS",
        "goal": 5
    },
    "1062": {
        "name": "ACH_SCAVENGE_PLAY_C6_FINALE",
        "goal": 5
    },
    "1063": {
        "name": "ACH_COMPLETE_THE_SACRIFICE",
        "goal": 1
    },
    "1064": {
        "name": "ACH_SACRIFICE_BILL",
        "goal": 1
    },
    "1065": {
        "name": "ACH_KILL_SPECIAL_WITH_BARREL",
        "goal": 1
    },
    "1066": {
        "name": "ACH_RUN_ALL_GENERATORS",
        "goal": 1
    },
    "1067": {
        "name": "ACH_VS_PREVENT_SACRIFICE",
        "goal": 1
    },
    "1068": {
        "name": "ACH_SURVIVE_COLD_STREAM",
        "goal": 1
    },
    "1069": {
        "name": "ACH_VS_COMPLETE_DEAD_AIR",
        "goal": 1
    },
    "1070": {
        "name": "ACH_COLLECT_HOLIDAY_GIFTS",
        "goal": 3
    },
    "1071": {
        "name": "ACH_HELP_FREE_PLAYER_SURVIVE",
        "goal": 1
    },
    "1072": {
        "name": "ACH_HELP_FREE_CHRISTMAS_PLAYER_SURVIVE",
        "goal": 1
    },
    "1073": {
        "name": "ACH_SURVIVAL_BRONZE_MEDAL",
        "goal": 1
    },
    "1074": {
        "name": "ACH_SURVIVAL_SILVER_MEDAL",
        "goal": 1
    },
    "1075": {
        "name": "ACH_SURVIVAL_GOLD_MEDAL",
        "goal": 1
    },
    "1076": {
        "name": "ACH_SURVIVE_LIGHTHOUSE",
        "goal": 1
    },
    "1077": {
        "name": "ACH_SURVIVE_LIGHTHOUSE_EXPERT_REALISM",
        "goal": 1
    },
    "1078": {
        "name": "ACH_COLLECT_GOLDEN_CROWBARS",
        "goal": 22
    },
    "1079": {
        "name": "ACH_REVIVE_WITH_ACTIVE_TANK",
        "goal": 1
    },
    "1080": {
        "name": "ACH_VS_SPIT_ON_CHARGED_PLAYER",
        "goal": 1
    },
    "1081": {
        "name": "ACH_VS_SPIT_ON_POUNCED_PLAYER",
        "goal": 1
    },
    "1082": {
        "name": "ACH_VS_SPIT_ON_GAS_CANS",
        "goal": 20
    },
    "1083": {
        "name": "ACH_VS_CHARGER_INSTANT_KILL",
        "goal": 1
    },
    "1084": {
        "name": "ACH_VS_BILE_PLAYER_NO_LINE_OF_SIGHT",
        "goal": 1
    },
    "1085": {
        "name": "ACH_RESCUE_X_PLAYERS_TOGETHER",
        "goal": 1
    },
    "1086": {
        "name": "ACH_FREE_SELF_FROM_SMOKER_WITH_MELEE",
        "goal": 1
    },
    "1087": {
        "name": "ACH_KILL_LEAPING_HUNTER_WITH_SHOTGUN",
        "goal": 1
    },
    "1088": {
        "name": "ACH_DESTROY_TANK_ROCK",
        "goal": 1
    },
    "1089": {
        "name": "ACH_ONE_SHOT_KILL_WITCH_BRIDE",
        "goal": 1
    },
    "1090": {
        "name": "ACH_CAUSE_X_POUNCE_DAMAGE",
        "goal": 1
    },
    "1091": {
        "name": "ACH_KILL_X_JOCKEYS_WITH_MELEE",
        "goal": 20
    },
    "1092": {
        "name": "ACH_SURVIVAL_VERSUS_X_MINUTES",
        "goal": 1
    },
    "1093": {
        "name": "ACH_KILL_X_INFECTED_LIFETIME",
        "goal": 53599
    },
    "1094": {
        "name": "ACH_ESCAPE_MALL_FINALE_NO_TANKS",
        "goal": 1
    },
    "1095": {
        "name": "ACH_FIND_LIGHTHOUSE_HIDDEN_ROOM",
        "goal": 1
    },
    "1096": {
        "name": "ACH_EARN_ALL_BRONZE_MEDALS",
        "goal": 43
    },
    "1097": {
        "name": "ACH_EARN_ALL_SILVER_MEDALS",
        "goal": 43
    },
    "1098": {
        "name": "ACH_EARN_ALL_GOLD_MEDALS",
        "goal": 43
    },
    "1099": {
        "name": "ACH_SURVIVAL_X_MINUTES",
        "goal": 1
    },
    "1100": {
        "name": "ACH_KILL_WITCH_MELEE_ONLY",
        "goal": 1
    },
    "1101": {
        "name": "ACH_CONCERT_FINALE_DONT_LEAVE_STAGE",
        "goal": 1
    },
    "1102": {
        "name": "ACH_LAST_STAND_TIMED",
        "goal": 1
    },
    "1103": {
        "name": "GLOBAL_GNOME_ALONE",
        "goal": 1
    }
};

function profileMetadata(user) {
    var metadata = user && user.metadata;
    if (typeof metadata === 'string') metadata = JSON.parse(metadata || '{}');
    return metadata || {};
}

function beforeAuthenticateLocalProfile(ctx, logger, nk, data) {
    var proof = ctx.env && ctx.env.LOCAL_PROFILE_KEY;
    var id = data.account && data.account.id;
    var vars = data.account && data.account.vars;
    // Trust the private local development host only. SteamID is an identifier,
    // not a password, and the proof is never retained in session variables.
    if (!proof || !/^[0-9a-f]{64}$/.test(proof) ||
        ['127.0.0.1', '::1', '::ffff:127.0.0.1'].indexOf(ctx.clientIp) < 0 ||
        typeof id !== 'string' || !/^steam-local-7656119\d{10}$/.test(id) ||
        !vars || vars.local_proof !== proof)
        throw new Error('Local profile authentication is unavailable.');
    var steamId = id.slice('steam-local-'.length);
    data.account.vars = {};
    var linked = nk.sqlQuery('SELECT id::text AS user_id FROM users WHERE custom_id = $1', [id]);

    // One-time recovery of device-era accounts. Choose the account with the
    // most unlocked achievements and greatest recorded progress; do not add
    // counters from duplicate profiles. Old records remain available to admins.
    var candidates = nk.sqlQuery(
        "SELECT u.id::text AS user_id FROM users u " +
        "WHERE u.custom_id IS NULL AND COALESCE(u.metadata->>'identity_superseded','false') <> 'true' " +
        "AND COALESCE(u.metadata->>'identity_source','') <> 'local_development' " +
        "AND (u.metadata->>'steam_id' = $1 OR EXISTS (SELECT 1 FROM storage p WHERE p.user_id=u.id " +
        "AND p.collection='player_profiles' AND p.key='steam' AND p.value->>'steam_id'=$1)) " +
        "ORDER BY (SELECT count(*) FROM storage s WHERE s.user_id=u.id AND s.collection='Achievements' AND s.value->>'achieved'='true') DESC, " +
        "(SELECT COALESCE(sum(CASE WHEN s.value->>'count' ~ '^[0-9]+$' THEN (s.value->>'count')::numeric ELSE 0 END),0) " +
        "FROM storage s WHERE s.user_id=u.id AND s.collection='Achievements') DESC, " +
        "u.update_time DESC,u.id LIMIT 100", [steamId]);
    if (linked.length || candidates.length) {
        var canonical = linked.length ? linked[0].user_id : candidates[0].user_id;
        if (!linked.length) {
        try {
            nk.linkCustom(canonical, id);
        } catch (error) {
            var concurrent = nk.sqlQuery('SELECT id::text AS user_id FROM users WHERE custom_id = $1', [id]);
            if (!concurrent.length || concurrent[0].user_id !== canonical) throw error;
        }
        }
        for (var i = 0; i < candidates.length; ++i) {
            if (candidates[i].user_id === canonical) continue;
            var archived = nk.usersGetId([candidates[i].user_id]);
            if (!archived.length) continue;
            var metadata = profileMetadata(archived[0]);
            metadata.identity_superseded = true;
            metadata.identity_status = 'Archived duplicate';
            nk.accountUpdateId(candidates[i].user_id, null, null, null, null, null, null, metadata);
        }
        if (candidates.length)
            logger.info('Recovered an existing local player profile; retained duplicate records for administration.');
    }
    return data;
}

function beforeLinkProfile(ctx, logger, nk, data) {
    // The custom binding is owned by the server, never by a client request.
    throw new Error('Custom profile links are managed by the online service.');
}

function rpcResolveFriendProfiles(ctx, logger, nk, payload) {
    requirePlayerIdentity(ctx, nk);
    var ids = JSON.parse(payload || '{}').steam_ids;
    if (!Array.isArray(ids) || ids.length > 1000 ||
        ids.some(function(id) { return typeof id !== 'string' || !/^7656119\d{10}$/.test(id); }))
        throw new Error('Invalid Steam friend identifiers.');
    var rows = nk.sqlQuery(
        "SELECT id::text AS user_id FROM users WHERE custom_id IN " +
        "(SELECT 'steam-local-' || value FROM jsonb_array_elements_text($1::jsonb)) " +
        "AND COALESCE(metadata->>'identity_superseded','false') <> 'true' ORDER BY id", [JSON.stringify(ids)]);
    return JSON.stringify({owners: rows.map(function(row) { return row.user_id; }).join(',')});
}

function beforeAuthenticateLegacyDevice(ctx, logger, nk, data) {
    if (ctx.env && ctx.env.LOCAL_PROFILE_KEY)
        throw new Error('Device authentication has been replaced by stable local profiles.');
    return data;
}

function rpcProfileStatus(ctx, logger, nk, payload) {
    if (!ctx.userId) throw new Error('Authenticated session required.');
    var users = nk.usersGetId([ctx.userId]);
    if (!users.length) return JSON.stringify({active:false});
    var metadata = profileMetadata(users[0]);
    var steamId = JSON.parse(payload || '{}').steam_id;
    var binding = nk.sqlQuery('SELECT custom_id FROM users WHERE id=$1::uuid', [ctx.userId]);
    return JSON.stringify({active: !!(binding.length &&
        binding[0].custom_id === 'steam-local-' + steamId &&
        metadata.steam_id === steamId && !metadata.identity_superseded)});
}

function migrateLegacyAchievements(ctx, nk, metadata) {
    if (metadata.achievement_schema === 2) return;
    var reads = [];
    Object.keys(ACHIEVEMENTS).forEach(function(id) {
        reads.push({collection:'l4d3_achievements',key:'achievement_'+id,userId:ctx.userId});
        reads.push({collection:'Achievements',key:ACHIEVEMENTS[id].name,userId:ctx.userId});
    });
    var objects = nk.storageRead(reads);
    var canonical = {};
    objects.forEach(function(o) { if (o.collection === 'Achievements') canonical[o.key] = true; });
    var writes = [];
    objects.forEach(function(o) {
        if (o.collection !== 'l4d3_achievements') return;
        var d = ACHIEVEMENTS[String(o.value.id)];
        if (!d || d.name !== o.value.name || d.goal !== o.value.goal || canonical[d.name] ||
            String(o.value.steam_id || '') !== String(metadata.steam_id || '')) return;
        writes.push({collection:'Achievements',key:d.name,userId:ctx.userId,value:o.value,
            version:'*',permissionRead:1,permissionWrite:0});
    });
    if (writes.length) nk.storageWrite(writes);
    metadata.achievement_schema = 2;
}

function rpcSaveAchievement(ctx, logger, nk, payload) {
    var request;
    try {
        request = JSON.parse(payload || '{}');
    } catch (error) {
        throw new Error('Invalid achievement mirror request.');
    }
    if (!ctx.userId) {
        throw new Error('Authenticated Nakama session required.');
    }

    var id = String(Number(request.id));
    var definition = ACHIEVEMENTS[id];
    if (!definition || definition.name !== request.name) {
        throw new Error('Unknown L4D3 achievement ID/name pair.');
    }

    var count = Number(request.count);
    var goal = Number(request.goal);
    if (goal !== definition.goal || count < 0 || count > goal || Math.floor(count) !== count ||
        typeof request.achieved !== 'boolean' || (request.achieved && count !== goal)) {
        throw new Error('Invalid achievement progress.');
    }

    var steamId = requireUnsanctionedPlayer(ctx, nk, request.steam_id);

    var unlockTime = Number(request.unlock_time) || 0;
    if (unlockTime < 0 || Math.floor(unlockTime) !== unlockTime) {
        throw new Error('Invalid achievement unlock timestamp.');
    }

    var old = nk.storageRead([
        { collection: 'Achievements', key: definition.name, userId: ctx.userId }
    ]);
    // Compare with the version actually loaded by the client. An administrative
    // deletion must not be undone by a delayed or retried old progress write.
    var currentVersion = old.length ? old[0].version : '*';
    if ((ctx.env && ctx.env.LOCAL_PROFILE_KEY && typeof request.base_version !== 'string') ||
        (typeof request.base_version === 'string' && request.base_version !== currentVersion))
        return JSON.stringify({status:'stale'});
    var version = '*';
    var achieved = request.achieved === true;
    for (var i = 0; i < old.length; ++i) {
        if (old[i].collection === 'Achievements') version = old[i].version;
        var prior = old[i].value;
        if (prior.name !== definition.name || prior.goal !== goal) continue;
        count = Math.max(count, Math.min(goal, Number(prior.count) || 0));
        if (prior.achieved) {
            achieved = true;
            var previousTime = Number(prior.unlock_time) || 0;
            if (previousTime && (!unlockTime || previousTime < unlockTime)) unlockTime = previousTime;
        }
    }
    var value = {
        schema: 1,
        game: 'l4d3',
        id: Number(id),
        name: definition.name,
        count: achieved ? definition.goal : count,
        goal: definition.goal,
        achieved: achieved,
        unlock_time: achieved ? (unlockTime || Math.floor(Date.now() / 1000)) : 0,
        source: 'game_client',
        steam_id: steamId
    };
    var acks = nk.storageWrite([{
        collection: 'Achievements',
        key: definition.name,
        userId: ctx.userId,
        value: value,
        version: version,
        permissionRead: 1,
        permissionWrite: 0
    }]);
    if (!acks || acks.length !== 1) {
        throw new Error('Nakama did not acknowledge the achievement storage write.');
    }

    value.status = 'saved';
    value.version = acks[0].version;
    return JSON.stringify(value);
}

function requirePlayerIdentity(ctx, nk, claimedId) {
    if (!ctx.userId) throw new Error('Authenticated session required.');
    var users = nk.usersGetId([ctx.userId]);
    var meta = profileMetadata(users[0]);
    if (meta.identity_superseded) throw new Error('Profile is no longer associated.');
    var steamId = String(meta.steam_id || '');
    if (!steamId || !/^7656119\d{10}$/.test(steamId) ||
        (claimedId !== undefined && String(claimedId) !== steamId))
        throw new Error('Synchronize the player identity first.');
    if ((ctx.env && ctx.env.LOCAL_PROFILE_KEY) || meta.identity_source === 'local_development') {
        var binding = nk.sqlQuery('SELECT custom_id FROM users WHERE id=$1::uuid', [ctx.userId]);
        if (!binding.length || binding[0].custom_id !== 'steam-local-'+steamId)
            throw new Error('Profile is no longer associated.');
    }
    return steamId;
}

function ensureSurvivalLeaderboard(nk, mapName) {
    if (typeof mapName !== 'string' || !/^[A-Za-z0-9_]{1,48}$/.test(mapName)) {
        throw new Error('Invalid Survival map identifier.');
    }

    var leaderboardId = 'survival_' + mapName.toLowerCase();
    // Authoritative=true prevents direct client writes. Scores enter through this RPC.
    nk.leaderboardCreate(leaderboardId, true, 'desc', 'best', '', {
        game: 'l4d3',
        mode: 'survival',
        score_source: 'game'
    });
    return leaderboardId;
}

function rpcSubmitSurvivalScore(ctx, logger, nk, payload) {
    var request;
    try {
        request = JSON.parse(payload || '{}');
    } catch (error) {
        throw new Error('Invalid Survival score request.');
    }
    if (!ctx.userId) {
        throw new Error('Authenticated Nakama session required.');
    }

    var score = Number(request.score);
    if (Math.floor(score) !== score || score <= 0 || score > 2147483647) {
        throw new Error('Invalid Survival score.');
    }

    var steamId = requireUnsanctionedPlayer(ctx, nk, request.steam_id);
    var leaderboardId = ensureSurvivalLeaderboard(nk, request.map);

    var users = nk.usersGetId([ctx.userId]);
    var username = users.length ? users[0].username : ctx.username;
    var metadata = { source: 'game_client', steam_id: steamId, identity_verified: false };
    var record = nk.leaderboardRecordWrite(leaderboardId, ctx.userId, username || '', score, 0, metadata);
    return JSON.stringify({ leaderboard_id: leaderboardId, score: record.score, rank: record.rank });
}

// Device authentication owns the account. Steam identity is client-reported,
// not a linked or verified Steam login. Never use it as an authentication key.
function rpcSyncPlayerProfile(ctx, logger, nk, payload) {
    if (!ctx.userId) {
        throw new Error('Authenticated session required.');
    }
    var request = JSON.parse(payload || '{}');
    var steamId = typeof request.steam_id === 'string' ? request.steam_id : '';
    var displayName = typeof request.steam_name === 'string' ? request.steam_name.trim() : '';
    if (!/^7656119\d{10}$/.test(steamId) || !displayName ||
        displayName.length > 128 || /[\x00-\x1f\x7f]/.test(displayName)) {
        throw new Error('Invalid Steam profile.');
    }
    var accountUsers = nk.usersGetId([ctx.userId]);
    if (!accountUsers.length) throw new Error('Player profile was removed.');
    var metadata = profileMetadata(accountUsers[0]);
    if (metadata.identity_superseded) throw new Error('Profile is no longer associated.');
    var bound = nk.sqlQuery('SELECT id::text AS user_id FROM users WHERE custom_id=$1', ['steam-local-'+steamId]);
    if (bound.length && bound[0].user_id !== ctx.userId)
        throw new Error('Steam account already has a stable profile.');
    var selfBinding = nk.sqlQuery('SELECT custom_id FROM users WHERE id=$1::uuid', [ctx.userId]);
    var isLocalProfile = selfBinding.length && selfBinding[0].custom_id === 'steam-local-'+steamId;
    if (!isLocalProfile && ((ctx.env && ctx.env.LOCAL_PROFILE_KEY) || metadata.identity_source === 'local_development'))
        throw new Error('Profile is no longer associated.');
    if (selfBinding.length && selfBinding[0].custom_id && !isLocalProfile)
        throw new Error('Steam identity does not match this profile.');
    var previousProfiles = nk.storageRead([{collection: 'player_profiles', key: 'steam', userId: ctx.userId}]);
    var boundSteamId = String(metadata.steam_id ||
        (previousProfiles.length ? previousProfiles[0].value.steam_id : '') || '');
    if (boundSteamId && boundSteamId !== steamId)
        throw new Error('This account belongs to a different Steam ID.');
    // Keep the original Steam name in the private profile. Strip decorative
    // outer underscores from the readable name, and use a suffix only on collision.
    var visibleName = displayName.replace(/^[-_\s]+|[-_\s]+$/g, '') || displayName;
    var base = visibleName.replace(/[^a-zA-Z0-9_]/g, '_').replace(/_+/g, '_')
        .replace(/^_+|_+$/g, '').slice(0, 24) || 'Player';
    var username = base;
    var existing = nk.usersGetUsername([username]);
    var suffix = ctx.userId.replace(/-/g, '').slice(0, 8);
    if (existing.length && (existing[0].userId || existing[0].id) !== ctx.userId) {
        username = base + '_' + suffix;
        existing = nk.usersGetUsername([username]);
        if (existing.length && (existing[0].userId || existing[0].id) !== ctx.userId) {
            throw new Error('Player username collision. Please retry.');
        }
    }
    metadata.steam_id = steamId;
    metadata.steam_name = displayName;
    metadata.identity_source = isLocalProfile ? 'local_development' : 'steam_client';
    metadata.identity_verified = false;
    metadata.last_seen = Math.floor(Date.now() / 1000);
    migrateLegacyAchievements(ctx, nk, metadata);
    nk.accountUpdateId(ctx.userId, username, visibleName, null, null, null, null, metadata);
    // Existing legacy profile objects are preserved for migration; new profiles
    // keep identity in Players rather than creating another storage object.
    return JSON.stringify({ username: username, display_name: visibleName });
}

// One readable object per statistics tab. Versioned writes plus a bounded
// receipt ledger make retries of the same batch safe.
function rpcSubmitPlayerStatistics(ctx, logger, nk, payload) {
    var request = JSON.parse(payload || '{}');
    var steamId = requireUnsanctionedPlayer(ctx, nk, request.steam_id);
    var now = Math.floor(Date.now() / 1000);
    if (typeof request.run !== 'string' || !/^[0-9a-f]{32}$/.test(request.run) ||
        !Number.isSafeInteger(request.sequence) || request.sequence < 1 ||
        !Number.isSafeInteger(request.sent_at) || request.sent_at < now - 604800 ||
        request.sent_at > now + 300 || !Array.isArray(request.counters) ||
        request.counters.length < 1 || request.counters.length > 512)
        throw new Error('Invalid statistics batch.');

    var sections = ['Overview', 'Weapons', 'Versus', 'Survival', 'Scavenge'];
    var names = {
        Overview: /^(rounds_started|common_infected_killed|special_infected_killed|first_aid_kits_used|teammates_healed|pain_pills_used|adrenaline_used|defibrillators_used|pain_pills_shared|adrenaline_shared|teammates_revived|revived_by_teammates|friendly_fire_damage)$/,
        Weapons: /^weapons\.[A-Za-z0-9_]{1,48}\.(shots|common_kills|special_kills)$/,
        Versus: /^(halves_started|survivor_damage|boomer\.survivors_vomited_on|hunter\.successful_pounces|smoker\.survivors_caught|jockey\.successful_rides|charger\.survivors_carried|maps\.[A-Za-z0-9_]{1,48}\.halves_started)$/,
        Survival: /^(rounds_started|rounds_completed|best_time_ms|bronze_times|silver_times|gold_times|maps\.[A-Za-z0-9_]{1,48}\.(rounds_started|rounds_completed|best_time_ms))$/,
        Scavenge: /^(halves_started|matches_completed|matches_won|matches_tied|matches_lost|gas_cans_poured|survivor_damage|boomer\.survivors_vomited_on|hunter\.successful_pounces|smoker\.survivors_caught|jockey\.successful_rides|charger\.survivors_carried|maps\.[A-Za-z0-9_]{1,48}\.(halves_started|gas_cans_poured))$/
    };
    var touched = {};
    var seen = {};
    for (var i = 0; i < request.counters.length; ++i) {
        var c = request.counters[i];
        if (!c || sections.indexOf(c.section) < 0 || typeof c.name !== 'string' ||
            !names[c.section].test(c.name) || !Number.isSafeInteger(c.value) ||
            c.value < 1 || c.value > 2147483647 || typeof c.maximum !== 'boolean' ||
            c.maximum !== (c.section === 'Survival' && /(^|\.)best_time_ms$/.test(c.name)) ||
            /(^|\.)(__proto__|constructor|prototype)(\.|$)/.test(c.name))
            throw new Error('Invalid statistics counter.');
        var unique = c.section + ':' + c.name;
        if (seen[unique]) throw new Error('Duplicate statistics counter.');
        seen[unique] = true;
        touched[c.section] = true;
    }

    var ids = [{collection:'Statistics', key:'Synchronization', userId:ctx.userId}];
    sections.forEach(function(section) {
        if (touched[section]) ids.push({collection:'Statistics', key:section, userId:ctx.userId});
    });
    var objects = nk.storageRead(ids);
    var existing = {};
    objects.forEach(function(object) { existing[object.key] = object; });
    var receipt = existing.Synchronization;
    var runs = receipt && receipt.value.runs ? receipt.value.runs : {};
    Object.keys(runs).forEach(function(run) {
        if (runs[run].updated_at < now - 604800) delete runs[run];
    });
    if (runs[request.run] && runs[request.run].sequence >= request.sequence)
        return JSON.stringify({accepted:true, duplicate:true});
    if (!runs[request.run] && Object.keys(runs).length >= 64)
        throw new Error('Too many recent statistics sessions.');
    if (runs[request.run] && request.sequence !== runs[request.run].sequence + 1)
        throw new Error('Out of order statistics batch.');
    runs[request.run] = {sequence:request.sequence, updated_at:now};
    var users = nk.usersGetId([ctx.userId]);
    var display = users.length ? (users[0].displayName || users[0].username || '') : '';
    var data = {};
    sections.forEach(function(section) {
        if (!touched[section]) return;
        var old = existing[section];
        var value = old ? old.value : {schema:1, steam_id:steamId, counters:{}};
        if (value.steam_id !== steamId) throw new Error('Statistics identity mismatch.');
        value.player_name = display;
        value.updated_at = now;
        data[section] = value;
    });
    request.counters.forEach(function(c) {
        var parent = data[c.section].counters;
        var path = c.name.split('.');
        for (var j = 0; j < path.length - 1; ++j) {
            if (!parent[path[j]]) parent[path[j]] = {};
            parent = parent[path[j]];
        }
        var key = path[path.length - 1];
        var oldValue = Number(parent[key]) || 0;
        parent[key] = c.maximum ? Math.max(oldValue, c.value) :
            Math.min(9007199254740991, oldValue + c.value);
    });
    var writes = [{
        collection:'Statistics', key:'Synchronization', userId:ctx.userId,
        value:{schema:1, runs:runs}, version:receipt ? receipt.version : '*',
        permissionRead:0, permissionWrite:0
    }];
    sections.forEach(function(section) {
        if (!touched[section]) return;
        writes.push({collection:'Statistics', key:section, userId:ctx.userId,
            value:data[section], version:existing[section] ? existing[section].version : '*',
            permissionRead:1, permissionWrite:0});
    });
    nk.storageWrite(writes);
    return JSON.stringify({accepted:true});
}

// System-owned records. Never accept a player's session as moderation authority.
var NCZ_SYSTEM = '00000000-0000-0000-0000-000000000000';
var NCZ_COLLECTION = 'anticheat_sanctions';
var NCZ_REASONS = ['aim', 'eye_angles', 'speed', 'command', 'flood', 'name', 'mouse', 'strafe', 'attack', 'jump', 'convar'];
function nczServerRequest(ctx, payload) {
    if (ctx.userId && ctx.userId !== NCZ_SYSTEM) throw new Error('Server RPC only.');
    var p = JSON.parse(payload);
    var expected = ctx.env && ctx.env.ANTICHEAT_SERVER_KEY;
    if (!expected || typeof p.proof !== 'string' || p.proof.length !== expected.length)
        throw new Error('Server authentication required.');
    var mismatch = 0;
    for (var i = 0; i < expected.length; i++) mismatch |= expected.charCodeAt(i) ^ p.proof.charCodeAt(i);
    if (mismatch) throw new Error('Server authentication required.');
    return p;
}
function nczRequest(ctx, payload) {
    var p = nczServerRequest(ctx, payload);
    if (typeof p.steam_id !== 'string' || !/^7656119[0-9]{10}$/.test(p.steam_id))
        throw new Error('Invalid SteamID.');
    return p;
}
function nczRead(nk, id) {
    var rows = nk.storageRead([{collection: NCZ_COLLECTION, key: id, userId: NCZ_SYSTEM}]);
    return rows.length ? rows[0] : null;
}
function nczStatus(value, now) {
    if (!value || value.revoked || (!value.permanent && value.expires_at <= now))
        return {status: 'clear', minutes: 0, reason: 'none'};
    return {status: value.permanent ? 'permanent' : 'suspended',
            minutes: value.permanent ? 0 : Math.ceil((value.expires_at - now) / 60000),
            reason: value.reason};
}
// Enforce access on the backend, not just in a client menu. Read-only
// profile and sanction status remain accessible to suspended players.
function requireUnsanctionedPlayer(ctx, nk, claimedId) {
    var id = requirePlayerIdentity(ctx, nk, claimedId);
    var row = nczRead(nk, id);
    if (nczStatus(row && row.value, Date.now()).status !== 'clear')
        throw new Error('Online progression unavailable during an active sanction.');
    return id;
}
function rpcAnticheatCheck(ctx, logger, nk, payload) {
    var p = nczRequest(ctx, payload);
    var row = nczRead(nk, p.steam_id);
    return JSON.stringify(nczStatus(row && row.value, Date.now()));
}
// A player may read only their own status, never a claimed third-party ID.
function rpcAnticheatMyStatus(ctx, logger, nk, payload) {
    var id = requirePlayerIdentity(ctx, nk);
    var row = nczRead(nk, id);
    return JSON.stringify(nczStatus(row && row.value, Date.now()));
}
// Read-only, paginated feed for trusted moderation services. A normal
// player session cannot list other players' sanctions.
function rpcAnticheatListActive(ctx, logger, nk, payload) {
    var p = nczServerRequest(ctx, payload);
    var cursor = p.cursor || '';
    if (typeof cursor !== 'string' || cursor.length > 4096) throw new Error('Invalid cursor.');
    var page = nk.storageList(NCZ_SYSTEM, NCZ_COLLECTION, 100, cursor);
    var now = Date.now(), result = [];
    for (var i = 0; i < page.objects.length; i++) {
        var row = page.objects[i], value = row.value;
        var status = nczStatus(value, now);
        if (status.status !== 'clear')
            result.push({steam_id:row.key, status:status.status, reason:status.reason,
                         expires_at:value.expires_at, permanent:value.permanent});
    }
    return JSON.stringify({sanctions:result, cursor:page.cursor || '', generated_at:now});
}
function rpcAnticheatConfirm(ctx, logger, nk, payload) {
    var p = nczRequest(ctx, payload);
    if (NCZ_REASONS.indexOf(p.reason) < 0 || typeof p.request_id !== 'string' ||
        !/^[a-f0-9]{32}$/.test(p.request_id)) throw new Error('Invalid confirmation.');
    var now = Date.now();
    for (var attempt = 0; attempt < 4; attempt++) {
        var row = nczRead(nk, p.steam_id);
        var old = row && row.value;
        // One sanction per confirmed incident; never extend an active sanction
        // just because another server reports the same player.
        if (old && ((old.request_ids || []).indexOf(p.request_id) >= 0 ||
                    nczStatus(old, now).status !== 'clear'))
            return JSON.stringify(nczStatus(old, now));
        var strikes = Math.min(4, (old ? old.strikes : 0) + 1);
        var duration = [60, 1440, 10080, 0][strikes - 1];
        var ids = old && old.request_ids ? old.request_ids.slice(-31) : [];
        ids.push(p.request_id);
        var history = old && old.history ? old.history.slice(-7) : [];
        history.push({strike: strikes, reason: p.reason, issued_at: now,
                      expires_at: duration ? now + duration * 60000 : 0, permanent: duration === 0});
        var value = {steam_id: p.steam_id, strikes: strikes, reason: p.reason,
            issued_at: now, expires_at: duration ? now + duration * 60000 : 0,
            permanent: duration === 0, revoked: false, request_ids: ids, history: history};
        try {
            nk.storageWrite([{collection: NCZ_COLLECTION, key: p.steam_id, userId: NCZ_SYSTEM,
                value: value, permissionRead: 0, permissionWrite: 0, version: row ? row.version : '*'}]);
            return JSON.stringify(nczStatus(value, now));
        } catch (e) { if (attempt === 3) throw e; }
    }
    throw new Error('Concurrent sanction update.');
}
// Local development only: a reversible UI/admission test. Never count it
// as a confirmed violation or replace an existing moderation record.
function rpcAnticheatLocalTest(ctx, logger, nk, payload) {
    var p = nczRequest(ctx, payload);
    if (!ctx.env.LOCAL_PROFILE_KEY ||
        ['127.0.0.1', '::1', '::ffff:127.0.0.1'].indexOf(ctx.clientIp) < 0)
        throw new Error('Local development test only.');
    if (nczRead(nk, p.steam_id)) throw new Error('An existing sanction record must be preserved.');
    var now = Date.now(), value = {steam_id:p.steam_id, strikes:0, reason:'aim',
        issued_at:now, expires_at:now+60*60000, permanent:false, revoked:false,
        test_only:true, request_ids:[], history:[]};
    nk.storageWrite([{collection:NCZ_COLLECTION, key:p.steam_id, userId:NCZ_SYSTEM,
        value:value, permissionRead:0, permissionWrite:0, version:'*'}]);
    return JSON.stringify(nczStatus(value, now));
}
function rpcAnticheatRevoke(ctx, logger, nk, payload) {
    var p = nczRequest(ctx, payload);
    var row = nczRead(nk, p.steam_id);
    if (row) {
        row.value.revoked = true;
        row.value.revoked_at = Date.now();
        nk.storageWrite([{collection: NCZ_COLLECTION, key: p.steam_id, userId: NCZ_SYSTEM,
            value: row.value, permissionRead: 0, permissionWrite: 0, version: row.version}]);
    }
    return JSON.stringify(nczStatus(null, Date.now()));
}
function InitModule(ctx, logger, nk, initializer) {
    initializer.registerBeforeAuthenticateCustom(beforeAuthenticateLocalProfile);
    initializer.registerBeforeAuthenticateDevice(beforeAuthenticateLegacyDevice);
    initializer.registerBeforeLinkCustom(beforeLinkProfile);
    initializer.registerBeforeUnlinkCustom(beforeLinkProfile);
    initializer.registerRpc('profile_status', rpcProfileStatus, false);
    initializer.registerRpc('resolve_friend_profiles', rpcResolveFriendProfiles, false);
    initializer.registerRpc('sync_player_profile', rpcSyncPlayerProfile, false);
    initializer.registerRpc('save_achievement', rpcSaveAchievement, false);
    initializer.registerRpc('mirror_steam_achievement', rpcSaveAchievement, false);
    initializer.registerRpc('submit_survival_score', rpcSubmitSurvivalScore, false);
    initializer.registerRpc('submit_player_statistics', rpcSubmitPlayerStatistics, false);
    initializer.registerRpc('l4d3_mirror_steam_achievement', rpcSaveAchievement, false);
    initializer.registerRpc('l4d3_submit_survival_score', rpcSubmitSurvivalScore, false);
    initializer.registerRpc('anticheat_check_sanction', rpcAnticheatCheck, false);
    initializer.registerRpc('anticheat_my_status', rpcAnticheatMyStatus, false);
    initializer.registerRpc('anticheat_list_active', rpcAnticheatListActive, false);
    initializer.registerRpc('anticheat_local_test', rpcAnticheatLocalTest, false);
    initializer.registerRpc('anticheat_confirm_violation', rpcAnticheatConfirm, false);
    initializer.registerRpc('anticheat_revoke_sanction', rpcAnticheatRevoke, false);
    logger.info('L4D3 Nakama achievement and Survival leaderboard RPCs registered (' + Object.keys(ACHIEVEMENTS).length + ' achievements).');
}
