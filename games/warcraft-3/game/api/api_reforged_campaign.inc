/* The natives Reforged's own campaign and its Blizzard.j call beyond those other Reforged-era maps use. A native the
 * engine lacks ends the script thread that called it, and these stand in the middle of every mission's start and
 * cutscenes, so the ones without an effect here are present too, and say so once.
 * docs/games/warcraft-3/reforged-art.md lists what each does. */

CONVERT_FUNC(FogStyle, fogstyle)
CONVERT_FUNC(ItemTag, itemtag)
CONVERT_FUNC(EquipmentType, equipmenttype)
CONVERT_FUNC(LoadoutSlot, loadoutslot)

#define REFORGED_NATIVE_WITHOUT_EFFECT(NAME, RESULT) \
uint32_t NAME(jass_t *j) { \
    static bool told; \
    (void)j; \
    if (!told) fprintf(stderr, "WC3: %s has no effect\n", #NAME); \
    told = true; \
    return RESULT; \
}

/* TODO: faces do not move (FaceFX data), no depth of field, no glow switch, no button highlights, no command events. */
REFORGED_NATIVE_WITHOUT_EFFECT(SetSoundFacialAnimationLabel, jass_pushboolean(j, false))
REFORGED_NATIVE_WITHOUT_EFFECT(SetSoundFacialAnimationGroupLabel, jass_pushboolean(j, false))
REFORGED_NATIVE_WITHOUT_EFFECT(SetSoundFacialAnimationSetFilepath, jass_pushboolean(j, false))
REFORGED_NATIVE_WITHOUT_EFFECT(SetCinematicAudio, 0)
REFORGED_NATIVE_WITHOUT_EFFECT(BlzCameraSetupSetCameraType, 0)
REFORGED_NATIVE_WITHOUT_EFFECT(BlzSetCameraAllowsHotkeyTargetLock, 0)
REFORGED_NATIVE_WITHOUT_EFFECT(CameraSetDepthOfFieldScale, 0)
REFORGED_NATIVE_WITHOUT_EFFECT(CameraSetFocalDistance, 0)
REFORGED_NATIVE_WITHOUT_EFFECT(BlzShowUnitTeamGlow, 0)
REFORGED_NATIVE_WITHOUT_EFFECT(CreateCommandButtonEffect, jass_pushnullhandle(j, "commandbuttoneffect"))
REFORGED_NATIVE_WITHOUT_EFFECT(CreateUpgradeCommandButtonEffect, jass_pushnullhandle(j, "commandbuttoneffect"))
REFORGED_NATIVE_WITHOUT_EFFECT(CreateLearnCommandButtonEffect, jass_pushnullhandle(j, "commandbuttoneffect"))
REFORGED_NATIVE_WITHOUT_EFFECT(DestroyCommandButtonEffect, 0)
REFORGED_NATIVE_WITHOUT_EFFECT(TriggerRegisterCommandEvent, jass_pushnullhandle(j, "event"))
REFORGED_NATIVE_WITHOUT_EFFECT(TriggerRegisterUpgradeCommandEvent, jass_pushnullhandle(j, "event"))
REFORGED_NATIVE_WITHOUT_EFFECT(DestroyMinimapIcon, 0)
REFORGED_NATIVE_WITHOUT_EFFECT(SetMinimapIconVisible, 0)
REFORGED_NATIVE_WITHOUT_EFFECT(SetMinimapIconOrphanDestroy, 0)

uint32_t MathRound(jass_t *j) { return jass_pushinteger(j, (int32_t)floorf(jass_checknumber(j, 1) + 0.5f)); }
uint32_t BlzIsSelectionEnabled(jass_t *j) { return jass_pushboolean(j, true); } /* EnableSelect does nothing either */

/* A name of UI\war3skins.txt as the local player's race has it. */
uint32_t SkinManagerGetLocalPath(jass_t *j) {
    gameClient_t *client = currentplayer ? PLAYER_CLIENT(currentplayer) : NULL;
    cstring_t const path = Theme_PlayerString(client, jass_checkstring(j, 1), "");
    return jass_pushstring(j, path ? path : "");
}

/* The share of its damage a player's side deals; how Reforged's campaign sets its difficulty. */
uint32_t SetPlayerHandicapDamage(jass_t *j) {
    player_t *player = jass_checkhandle(j, 1, "player");
    if (player) PLAYER_CLIENT(player)->jass.handicap_damage = MAX(0.0f, jass_checknumber(j, 2)) - 1.0f;
    return 0;
}
uint32_t GetPlayerHandicapDamage(jass_t *j) {
    player_t *player = jass_checkhandle(j, 1, "player");
    return jass_pushnumber(j, player ? 1.0f + PLAYER_CLIENT(player)->jass.handicap_damage : 1.0f);
}

uint32_t SaveGameCheckpoint(jass_t *j) {
    cstring_t name = jass_checkstring(j, 1);
    if (!G_RequestScriptSaveGame(name)) fprintf(stderr, "WC3 SaveGameCheckpoint: '%s' cannot be saved now\n", name);
    return 0;
}

/* The line and the speaker of a cutscene's sound, as string keys of the map. */
static uint32_t JassSetDialogueKey(jass_t *j, uint32_t index) {
    gsound_t *sound = jass_checkhandle(j, 1, "sound");
    cstring_t key = jass_checkstring(j, 2);
    bool const fits = sound && key && strlen(key) < DIALOGUE_KEY_MAX;
    if (fits) strlcpy(sound->dialogue_keys[index], key, DIALOGUE_KEY_MAX);
    else if (sound) fprintf(stderr, "WC3: dialogue key '%s' is too long; the line stays without it\n", key ? key : "");
    return jass_pushboolean(j, fits);
}
static uint32_t JassDialogueKey(jass_t *j, uint32_t index) {
    gsound_t *sound = jass_checkhandle(j, 1, "sound");
    return jass_pushstring(j, sound ? sound->dialogue_keys[index] : "");
}
uint32_t SetDialogueSpeakerNameKey(jass_t *j) { return JassSetDialogueKey(j, 0); }
uint32_t GetDialogueSpeakerNameKey(jass_t *j) { return JassDialogueKey(j, 0); }
uint32_t SetDialogueTextKey(jass_t *j) { return JassSetDialogueKey(j, 1); }
uint32_t GetDialogueTextKey(jass_t *j) { return JassDialogueKey(j, 1); }

/* TODO: the move eases by CameraSetupApply's own curve, not by the given times of speeding up and slowing down. */
uint32_t BlzCameraSetupApplyForceDurationSmooth(jass_t *j) {
    API_EACH_PLAYER(BlzCameraSetupApplyForceDurationSmooth);
    G_ApplyCameraSetup(jass_checkhandle(j, 1, "camerasetup"), jass_checkboolean(j, 2), false, 0.0f,
                       jass_checknumber(j, 3) * 1000);
    return 0;
}

/* TODO: a lasting icon; the place is pinged when the mission marks it, so a quest's goal is still shown. */
#define MINIMAP_ICON_PING 5.0f // seconds; an Alt-click's length (WC3_SIGNAL_PING_DURATION)
static uint32_t JassMinimapIcon(jass_t *j, vec2_t const *at, int color) {
    color32_t const tint = MAKE(color32_t, (uint8_t)jass_checkinteger(j, color),
        (uint8_t)jass_checkinteger(j, color + 1), (uint8_t)jass_checkinteger(j, color + 2), 255);
    if (at && currentplayer) G_SendMinimapPing(PLAYER_CLIENT(currentplayer), at, MINIMAP_ICON_PING, tint, 0);
    else if (at) FOR_LOOP(i, game.max_clients) G_SendMinimapPing(&game.clients[i], at, MINIMAP_ICON_PING, tint, 0);
    return jass_pushnullhandle(j, "minimapicon");
}
uint32_t CreateMinimapIcon(jass_t *j) {
    vec2_t const at = { jass_checknumber(j, 1), jass_checknumber(j, 2) };
    return JassMinimapIcon(j, &at, 3);
}
uint32_t CreateMinimapIconAtLoc(jass_t *j) { return JassMinimapIcon(j, jass_checkhandle(j, 1, "location"), 2); }
uint32_t CreateMinimapIconOnUnit(jass_t *j) {
    edict_t *unit = jass_checkhandle(j, 1, "unit");
    return JassMinimapIcon(j, unit ? &unit->s.origin2 : NULL, 2);
}

/* As BlzCreateDestructableWithSkinPitchRollColor: the tilt, the colour and the skin are not shown. */
static uint32_t JassTiltedDestructable(jass_t *j, bool with_z, bool dead) {
    uint32_t const id = (uint32_t)jass_checkinteger(j, 1);
    float const x = jass_checknumber(j, 2), y = jass_checknumber(j, 3);
    float const z = with_z ? jass_checknumber(j, 4) : CM_GetHeightAtPoint(x, y);
    int const face = with_z ? 5 : 4; /* then roll, pitch, scale, variation, skin */
    float const scale = jass_checknumber(j, face + 3);
    uint32_t const variation = (uint32_t)MAX(0, jass_checkinteger(j, face + 4));
    float const facing = DEG2RAD(jass_checknumber(j, face));
    edict_t *made = dead ? G_CreateDeadDestructable(id, x, y, z, facing, scale, variation) :
        G_CreateDestructable(id, x, y, z, facing, scale, variation);
    return jass_pushlighthandle(j, made, "destructable");
}
uint32_t BlzCreateDestructableWithSkinPitchRoll(jass_t *j) { return JassTiltedDestructable(j, false, false); }
uint32_t BlzCreateDestructableZWithSkinPitchRoll(jass_t *j) { return JassTiltedDestructable(j, true, false); }
uint32_t BlzCreateDestructableZWithSkinPitchRollColor(jass_t *j) { return JassTiltedDestructable(j, true, false); }
uint32_t BlzCreateDeadDestructableWithSkinPitchRoll(jass_t *j) { return JassTiltedDestructable(j, false, true); }
uint32_t BlzCreateDeadDestructableZWithSkinPitchRoll(jass_t *j) { return JassTiltedDestructable(j, true, true); }
