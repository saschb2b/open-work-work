#ifdef BZ_TESTS
/*
 * t_fog_state_natives.c - IsVisibleToPlayer, IsFoggedToPlayer, IsMaskedToPlayer and their Location forms answer
 * from the player's fog (issue #762), as 1.29.2 measured them with tools/parity/probes/fog-state-natives.j
 * (docs/games/warcraft-3/fog-and-cinematics.md#asking-the-fog-from-jass). Each point has exactly one state: known once
 * explored or with the black mask off, visible when known and in sight or with fog off, else masked.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
bool run_test_jass(cstring_t src);

/* Each step asserts the three points' states as 1.29.2 gave them ("vfm": visible, fogged, masked; then the Location
 * forms), then changes fog for the next: F is past the footman's sight on the +-1024 test map and never seen, U is
 * the footman's own point, O lies past the world bounds. */
static cstring_t const fsn_script =
    "globals\n  player p = null\n  real fx = 800.0\n  real fy = 800.0\n  real ox = 0.0\n  real oy = 0.0\n"
    "  fogmodifier fm = null\nendglobals\n"
    "function B2S takes boolean b returns string\n  if b then\n    return \"1\"\n  endif\n  return \"0\"\nendfunction\n"
    "function At takes real x, real y returns string\n"
    "  local location l = Location(x, y)\n"
    "  local string s = B2S(IsVisibleToPlayer(x, y, p)) + B2S(IsFoggedToPlayer(x, y, p))"
    " + B2S(IsMaskedToPlayer(x, y, p))\n"
    "  set s = s + \"/\" + B2S(IsLocationVisibleToPlayer(l, p)) + B2S(IsLocationFoggedToPlayer(l, p))"
    " + B2S(IsLocationMaskedToPlayer(l, p))\n"
    "  call RemoveLocation(l)\n"
    "  return s\n"
    "endfunction\n"
    "function Expect takes string tag, string f, string u, string o returns nothing\n"
    "  local string got = \"F=\" + At(fx, fy) + \" U=\" + At(0.0, 0.0) + \" O=\" + At(ox, oy)\n"
    "  local string want = \"F=\" + f + \"/\" + f + \" U=\" + u + \"/\" + u + \" O=\" + o + \"/\" + o\n"
    "  call BJassAssert(got == want, tag + \": \" + got + \", 1.29.2 \" + want)\n"
    "endfunction\n"
    "function s1 takes nothing returns nothing\n"
    "  call Expect(\"start\", \"001\", \"100\", \"001\")\n"
    "  call FogMaskEnable(false)\n"
    "endfunction\n"
    "function s2 takes nothing returns nothing\n  call Expect(\"mask-off\", \"010\", \"100\", \"010\")\n"
    "  call FogMaskEnable(true)\n  call FogEnable(false)\nendfunction\n"
    "function s3 takes nothing returns nothing\n"
    "  call Expect(\"fog-off\", \"001\", \"100\", \"001\")\n"
    "  call FogMaskEnable(false)\n"
    "endfunction\n"
    "function s4 takes nothing returns nothing\n  call Expect(\"both-off\", \"100\", \"100\", \"100\")\n"
    "  call FogEnable(true)\n  call FogMaskEnable(true)\nendfunction\n"
    "function s5 takes nothing returns nothing\n  call Expect(\"both-on\", \"001\", \"100\", \"001\")\n"
    "  set fm = CreateFogModifierRadius(p, FOG_OF_WAR_VISIBLE, fx, fy, 300.0, true, false)\n"
    "  call FogModifierStart(fm)\nendfunction\n"
    "function s6 takes nothing returns nothing\n  call Expect(\"modifier\", \"100\", \"100\", \"001\")\n"
    "  call FogModifierStop(fm)\n  call DestroyFogModifier(fm)\nendfunction\n"
    "function s7 takes nothing returns nothing\n"
    "  call Expect(\"explored\", \"010\", \"100\", \"001\")\n"
    "  call FogMaskEnable(false)\n"
    "endfunction\n"
    "function s8 takes nothing returns nothing\n  call Expect(\"explored-mask-off\", \"010\", \"100\", \"010\")\n"
    "  call FogMaskEnable(true)\n  call FogEnable(false)\nendfunction\n"
    "function s9 takes nothing returns nothing\n  call Expect(\"explored-fog-off\", \"100\", \"100\", \"001\")\n"
    "  call FogEnable(true)\nendfunction\n"
    "function main takes nothing returns nothing\n"
    "  set p = Player(0)\n"
    "  set ox = GetRectMaxX(GetWorldBounds()) + 1000.0\n"
    "  set oy = GetRectMaxY(GetWorldBounds()) + 1000.0\n"
    "endfunction\n";

TEST(wc3_fog_state_natives, each_point_answers_one_state_as_retail_does) {
    static cstring_t const steps[] = { "s1", "s2", "s3", "s4", "s5", "s6", "s7", "s8", "s9", NULL };
    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
    T_ASSERT(run_test_jass(fsn_script));
    edict_t *mine = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0.0f, 0.0f);
    mine->s.player = 0, mine->svflags |= SVF_MONSTER, mine->s.model = 1;
    mine->runtime.sight_radius.day = mine->runtime.sight_radius.night = 400.0f; /* the fixture has no sight data */
    level.started = level.scriptsStarted = true;
    globals.RunFrame();
    for (cstring_t const *step = steps; *step && !jass_rterror_pending(level.vm); step++) {
        jass_callbyname(level.vm, *step, false);
        globals.RunFrame();
    }
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "JASS: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
}
#endif
