#ifndef r_shader_h
#define r_shader_h

#include "renderer/r_local.h"
#include "renderer/shader_desc.h"

/* sceneLight_t's uniforms (r_local.h), for a program whose state has a `scene` member. */
#define BZ_SCENE_UNIFORMS \
    UNIFORM_AT(scene.mode, lightMode, UT_INT, PRECISION_LOW), \
    UNIFORM_AT(scene.eye, eye, UT_FLOAT_VEC3, PRECISION_HIGH), \
    UNIFORM_AT(scene.toSun, toSun, UT_FLOAT_VEC3, PRECISION_LOW), \
    UNIFORM_AT(scene.sunColor, sunColor, UT_FLOAT_VEC3, PRECISION_LOW)

/* lightingMode_t and surfaceKind_t in GLSL; C enums cannot be stringified, so the values are checked in r_shader.c. */
#define BZ_LIGHTING_MODES_GLSL "const int LIGHTING_ENHANCED = 1;\n"
#define BZ_SURFACES_GLSL "const int SURFACE_PLAIN = 0;\nconst int SURFACE_RELIEF = 1;\nconst int SURFACE_WATER = 2;\n"

/* Enhanced fog (docs/video-and-graphics-options.md#enhanced-lighting). Visibility is 1 to fog start, 0 from fog end,
 * (1 - t^2)^2 between: haze thickening from the start, flat at both ends where the linear ramp has corners. The haze
 * colour is the authored one plus sunlight scattered toward the eye, a cos^4 lobe around the sun screened on so it
 * only adds; a zero u_toSun gives none. */
#define BZ_ENHANCED_FOG_FUNCS \
    "const float ENH_FOG_STEP_RANGE = 0.0001;\n" /* world units; a shorter fog range is Classic's step at fog start */ \
    "const float ENH_GLOW_POWER = 4.0;\n" /* lobe exponent; halves the glow 33 degrees off the sun, no sun disc */ \
    "const float ENH_GLOW_MIN = 0.04;\n" /* display; peak glow in black fog under a white sun (10/255) */ \
    "const float ENH_GLOW_HAZE = 0.4;\n" /* display per fog luma; brighter fog scatters more (mid grey +0.12) */ \
    "const vec3 ENH_LUMA = vec3(0.299, 0.587, 0.114);\n" /* Rec. 601 luma of the display-space fog colour */ \
    "float enh_fog_visibility(float depth, vec2 fogParams) {\n" \
    "  float range = fogParams.y - fogParams.x;\n" \
    "  if (abs(range) <= ENH_FOG_STEP_RANGE) return depth <= fogParams.x ? 1.0 : 0.0;\n" \
    "  float t = clamp((depth - fogParams.x) / range, 0.0, 1.0);\n" \
    "  float clear = 1.0 - t * t;\n" \
    "  return clear * clear;\n" \
    "}\n" \
    "vec3 enh_fog_color(vec3 fogColor, vec3 viewDir, vec3 toSun, vec3 sunColor) {\n" \
    "  float lobe = pow(max(dot(viewDir, toSun), 0.0), ENH_GLOW_POWER);\n" \
    "  float amount = ENH_GLOW_MIN + ENH_GLOW_HAZE * dot(fogColor, ENH_LUMA);\n" \
    "  vec3 glow = clamp(sunColor, 0.0, 1.0) * (lobe * amount);\n" \
    "  return fogColor + max(1.0 - fogColor, 0.0) * glow;\n" \
    "}\n"

/* Identity up to start, then a shoulder that approaches start + range; slope 1 at start, so there is no crease. Shared
 * by the light, the tone curve and lit particles. */
#define BZ_ENHANCED_KNEE_GLSL \
    "vec3 enh_knee(vec3 x, float start, float range) {\n" \
    "  vec3 over = max(x - start, 0.0);\n" \
    "  return min(x, start) + range * over / (over + range);\n" \
    "}\n"

/* Enhanced lighting and materials, per pixel, for programs with u_lights/u_lightCount
 * (docs/video-and-graphics-options.md#enhanced-lighting). After BZ_ENHANCED_FOG_GLSL (ENH_LUMA, LIGHTING_ENHANCED).
 * - enh_lighting: the lights summed on the display scale they were authored on, as Classic sums them, with a soft
 *   terminator and a sky/ground fill. Light 0, the sun with the scene ambient folded in, trades fill for key: shade
 *   turns cooler and, on maps lit flatter than ENH_FILL_SHARE, up to 35 % deeper, and what the fill gave up goes into
 *   the key so flat lit ground keeps Classic's light. A steeper N.L ramp shapes slopes. The sum goes through a knee
 *   instead of Classic's clip and is decoded to linear once (squared).
 * - enh_tone: a little desaturation of bright pixels (the neon off sunlit grass), a hue-keeping shoulder, the encode.
 *   ACES and AgX darkened dusk and night by 30 to 60 % and were rejected.
 * - enh_material: a sky rim at grazing views and a broad sun sheen on pale, unsaturated texels (stone, metal, bone),
 *   none on grass, cloth or team colour. enh_relief: Mikkelsen's derivative bump from the texel's luma, read with a mip
 *   bias so it does not flicker; models and cliffs only, ground tiles would read the next atlas tile at cell edges.
 * - enh_water: the lit water texture, a Fresnel share of the sky (fog colour or the cool ambient) and a sun glint on
 *   the rippled normal. */
#define BZ_ENHANCED_LIGHT_GLSL \
    BZ_ENHANCED_KNEE_GLSL \
    "const int ENH_LIGHT_OMNI = 0;\n" /* light[0].w of a point light (R_MODEL_LIGHT_OMNI) */ \
    "const int ENH_LIGHT_DIRECT = 1;\n" /* light[0].w of a directional light; any other is ambient */ \
    "const float ENH_TINY = 0.000001;\n" /* guards divisions by a length or a luma that can be zero */ \
    "const float ENH_WRAP = 0.25;\n" /* N.L; half-width of the soft terminator, shadow-map acne stays Classic's */ \
    "const float ENH_GROUND = 0.5;\n" /* share of the fill facing straight down; walls 0.75, flat ground 1 */ \
    "const float ENH_FILL_SHARE = 0.22;\n" /* target ambient share of flat lit ground; flatter maps are deepened */ \
    "const float ENH_FILL_MIN = 0.65;\n" /* shade is never deepened by more than 35 % */ \
    "const vec3 ENH_SKY_TINT = vec3(0.8, 1.0, 1.45);\n" /* cool fill of luma 1: same brightness, bluer shade */ \
    "const float ENH_SUN_MIN_Z = 0.25;\n" /* lowest sun height the calibration follows; keeps the key gain < 2 */ \
    "const float ENH_KEY_CONTRAST = 1.5;\n" /* N.L exponent around flat ground: sun-facing brighter, grazing darker */ \
    "const float ENH_KNEE_START = 0.85;\n" /* display light sum where Classic's clip becomes a shoulder */ \
    "const float ENH_KNEE_RANGE = 0.4;\n" /* headroom (asymptote 1.25): flat 1.0 -> 0.96, sun-facing 1.5 -> 1.10 */ \
    "const float ENH_OMNI_RADIUS = 64.0;\n" /* world units; Classic's point-light falloff 1 / (d / 64 + 1)^2 */ \
    "const float ENH_EXPOSURE = 1.0;\n" /* linear gain; keeps night and shade where the light model put them */ \
    "const float ENH_DESATURATE = 0.12;\n" /* share of a bright pixel's colour replaced by its luminance */ \
    "const float ENH_DESATURATE_FULL = 0.25;\n" /* linear luminance where it is reached (0.5 on screen) */ \
    "const float ENH_SHOULDER_START = 0.7;\n" /* linear (0.84 on screen); brighter pixels roll off, hue kept */ \
    "const float ENH_RIM = 0.5;\n" /* extra light at a grazing view of an up-facing face, share of the light */ \
    "const float ENH_RIM_POWER = 3.0;\n" /* exponent of 1 - |N.V|: 0.005 on ground from the game camera */ \
    "const float ENH_SHEEN = 0.12;\n" /* linear light of a full sheen under a white sun (+0.06 on white stone) */ \
    "const float ENH_SHEEN_POWER = 12.0;\n" /* Blinn-Phong exponent; half 19 degrees off the mirror: no hotspot */ \
    "const float ENH_SHEEN_LOW = 0.3;\n" /* darkest texel channel where the sheen starts: team colour stays 0 */ \
    "const float ENH_SHEEN_HIGH = 0.7;\n" /* darkest channel where it is full: pale stone, metal, bone */ \
    "const float ENH_WATER_MIRROR = 0.06;\n" /* sky share water reflects seen straight down (real water 0.02) */ \
    "const float ENH_WATER_FRESNEL = 3.0;\n" /* exponent toward full reflection: 0.07 from the game camera */ \
    "const float ENH_WATER_GLINT = 0.5;\n" /* linear light of a full sun glint under a white sun */ \
    "const float ENH_WATER_GLINT_POWER = 48.0;\n" /* 10 degrees wide: only ripples tilted to the mirror sparkle */ \
    "const float ENH_WATER_RELIEF = 2.0;\n" /* enh_relief amount for water: ripples twice the painted relief */ \
    "const float ENH_RELIEF_BIAS = 1.5;\n" /* mip bias of the height tap: smooth over ~3 pixels, no flicker */ \
    "const float ENH_RELIEF_HEIGHT = 2.0;\n" /* world units of height per unit of texel luma */ \
    "const float ENH_RELIEF_SLOPE = 0.4;\n" /* steepest relief (22 degrees): one hard texel edge cannot flip it */ \
    "const vec3 ENH_LUMINANCE = vec3(0.2126, 0.7152, 0.0722);\n" /* Rec. 709 weights, for linear light */ \
    "float enh_wrap(float ndl) {\n" \
    "  float t = clamp(ndl + ENH_WRAP, 0.0, 2.0 * ENH_WRAP);\n" \
    "  return t * t / (4.0 * ENH_WRAP) + max(ndl - ENH_WRAP, 0.0);\n" \
    "}\n" \
    "vec3 enh_lighting(vec3 n, vec3 worldPos, float shadow) {\n" \
    "  float up = n.z * 0.5 + 0.5;\n" \
    "  vec3 sum = vec3(0.0);\n" \
    "  for (int i = 0; i < 8; ++i) {\n" \
    "    if (i >= u_lightCount) break;\n" \
    "    mat4 light = u_lights[i];\n" \
    "    int type = int(light[0].w + 0.5);\n" \
    "    vec3 direct = max(light[2].rgb * light[2].a, 0.0);\n" \
    "    vec3 ambient = max(light[3].rgb * light[3].a, 0.0);\n" \
    "    vec3 fill = ambient * mix(ENH_GROUND, 1.0, up);\n" \
    "    float lobe = 0.0;\n" \
    "    float atten = 1.0;\n" \
    "    if (type == ENH_LIGHT_DIRECT) {\n" \
    "      vec3 toLight = normalize(-light[1].xyz);\n" \
    "      lobe = enh_wrap(dot(n, toLight));\n" \
    "      if (i == 0) {\n" \
    "        float level = max(toLight.z, ENH_SUN_MIN_Z);\n" \
    "        float sun = min(dot(direct, ENH_LUMA), 1.0);\n" \
    "        float share = dot(ambient, ENH_LUMA) / max(dot(ambient + direct * level, ENH_LUMA), ENH_TINY);\n" \
    "        float deep = mix(1.0, clamp(ENH_FILL_SHARE / max(share, ENH_TINY), ENH_FILL_MIN, 1.0), sun);\n" \
    "        vec3 sky = ambient * deep * mix(vec3(1.0), ENH_SKY_TINT, sun);\n" \
    "        fill = mix(ambient * (deep * ENH_GROUND), sky, up);\n" \
    "        direct = max(direct + (ambient - sky) / level, 0.0);\n" \
    "        lobe = level * pow(lobe / level, ENH_KEY_CONTRAST) * shadow;\n" \
    "      }\n" \
    "    } else if (type == ENH_LIGHT_OMNI) {\n" \
    "      vec3 delta = light[0].xyz - worldPos;\n" \
    "      float dist = length(delta);\n" \
    "      float fall = dist / ENH_OMNI_RADIUS + 1.0;\n" \
    "      atten = 1.0 / (fall * fall);\n" \
    "      lobe = enh_wrap(dot(n, delta) / max(dist, ENH_TINY));\n" \
    "    } else {\n" \
    "      fill += direct * mix(ENH_GROUND, 1.0, up);\n" \
    "    }\n" \
    "    sum += (fill + direct * lobe) * atten;\n" \
    "  }\n" \
    "  vec3 lit = enh_knee(sum, ENH_KNEE_START, ENH_KNEE_RANGE);\n" \
    "  return lit * lit;\n" \
    "}\n" \
    "vec3 enh_tone(vec3 c) {\n" \
    "  float luminance = dot(c, ENH_LUMINANCE);\n" \
    "  c = mix(c, vec3(luminance), ENH_DESATURATE * smoothstep(0.0, ENH_DESATURATE_FULL, luminance));\n" \
    "  float peak = max(c.r, max(c.g, c.b));\n" \
    "  if (peak > ENH_SHOULDER_START)\n" \
    "    c *= enh_knee(vec3(peak), ENH_SHOULDER_START, 1.0 - ENH_SHOULDER_START).x / peak;\n" \
    "  return sqrt(c);\n" \
    "}\n" \
    "float enh_height(vec4 texel) {\n" \
    "  return dot(texel.rgb, ENH_LUMA) * texel.a;\n" \
    "}\n" \
    "vec3 enh_relief(vec3 n, vec3 worldPos, float height, float amount) {\n" \
    "  vec3 dpx = dFdx(worldPos);\n" \
    "  vec3 dpy = dFdy(worldPos);\n" \
    "  vec3 r1 = cross(dpy, n);\n" \
    "  vec3 r2 = cross(n, dpx);\n" \
    "  float det = dot(dpx, r1);\n" \
    "  float area = abs(det);\n" \
    "  vec3 grad = (dFdx(height) * r1 + dFdy(height) * r2) * (sign(det) * ENH_RELIEF_HEIGHT * amount);\n" \
    "  if (area < ENH_TINY) return n;\n" \
    "  return normalize(area * n - grad * min(1.0, ENH_RELIEF_SLOPE * area / max(length(grad), ENH_TINY)));\n" \
    "}\n" \
    "vec3 enh_material(vec3 albedo, vec3 n, vec3 viewDir, vec3 toSun, vec3 sunColor, vec3 irradiance,\n" \
    "                  float shadow) {\n" \
    "  float pale = smoothstep(ENH_SHEEN_LOW, ENH_SHEEN_HIGH, min(albedo.r, min(albedo.g, albedo.b)));\n" \
    "  float rim = ENH_RIM * pow(1.0 - abs(dot(n, viewDir)), ENH_RIM_POWER) * (n.z * 0.5 + 0.5);\n" \
    "  float ndh = max(dot(n, normalize(toSun - viewDir + vec3(0.0, 0.0, ENH_TINY))), 0.0);\n" \
    "  float facing = clamp(dot(n, toSun) / ENH_WRAP, 0.0, 1.0);\n" \
    "  float sheen = ENH_SHEEN * pow(ndh, ENH_SHEEN_POWER) * pale * shadow * facing;\n" \
    "  vec3 sun = max(sunColor, 0.0);\n" \
    "  return enh_tone(albedo * albedo * irradiance * (1.0 + rim) * ENH_EXPOSURE + sun * sun * sheen);\n" \
    "}\n" \
    "vec3 enh_sky(vec3 fogColor) {\n" \
    "  return max(fogColor, min(u_lights[0][3].rgb * u_lights[0][3].a * ENH_SKY_TINT, 1.0));\n" \
    "}\n" \
    "vec3 enh_water(vec3 albedo, vec3 n, vec3 viewDir, vec3 toSun, vec3 sunColor, vec3 sky, vec3 irradiance,\n" \
    "               float shadow) {\n" \
    "  float grazing = pow(1.0 - abs(dot(n, viewDir)), ENH_WATER_FRESNEL);\n" \
    "  float mirror = ENH_WATER_MIRROR + (1.0 - ENH_WATER_MIRROR) * grazing;\n" \
    "  float ndh = max(dot(n, normalize(toSun - viewDir + vec3(0.0, 0.0, ENH_TINY))), 0.0);\n" \
    "  vec3 sun = max(sunColor, 0.0);\n" \
    "  vec3 c = mix(albedo * albedo * irradiance * ENH_EXPOSURE, sky * sky, mirror);\n" \
    "  return enh_tone(c + sun * sun * (ENH_WATER_GLINT * pow(ndh, ENH_WATER_GLINT_POWER) * shadow));\n" \
    "}\n" \
    /* The sun the material terms use: light 0 when directional, so a unit follows its own environment light. */ \
    "void enh_key(out vec3 toSun, out vec3 sunColor) {\n" \
    "  bool sun = u_lightCount > 0 && int(u_lights[0][0].w + 0.5) == ENH_LIGHT_DIRECT;\n" \
    "  toSun = sun ? normalize(-u_lights[0][1].xyz) : vec3(0.0);\n" \
    "  sunColor = sun ? u_lights[0][2].rgb * u_lights[0][2].a : vec3(0.0);\n" \
    "}\n"

/* Enhanced light for alpha-blended particles (smoke, dust, blood): a quad has no normal, so the sun share depends on
 * where the sun is relative to the view, and a puff's opaque core gets less of it than its thin edge. Never above
 * the texture's own colour, so effects stay recognisable; additive and modulated ones stay emissive. */
#define BZ_ENHANCED_PARTICLE_GLSL \
    BZ_LIGHTING_MODES_GLSL \
    BZ_ENHANCED_KNEE_GLSL \
    "const float ENH_PARTICLE_SUN = 0.7;\n" /* share of the sun a puff scatters to the eye from any side */ \
    "const float ENH_PARTICLE_FORWARD = 0.3;\n" /* extra share with the sun behind the puff (cos^2 lobe) */ \
    "const float ENH_PARTICLE_CORE = 0.35;\n" /* sunlight lost in a puff's opaque middle */ \
    "const float ENH_PARTICLE_KNEE = 0.8;\n" /* display light where a particle's light rolls off toward 1 */ \
    "vec3 enh_particle_light(vec3 albedo, vec3 viewDir, vec3 toSun, vec3 sunColor, vec3 ambient, float density,\n" \
    "                        float shadow) {\n" \
    "  float toward = max(dot(viewDir, toSun), 0.0);\n" \
    "  float share = (ENH_PARTICLE_SUN + ENH_PARTICLE_FORWARD * toward * toward)\n" \
    "    * (1.0 - ENH_PARTICLE_CORE * density) * shadow;\n" \
    "  return albedo * enh_knee(max(ambient, 0.0) + max(sunColor, 0.0) * share, ENH_PARTICLE_KNEE,\n" \
    "    1.0 - ENH_PARTICLE_KNEE);\n" \
    "}\n"

/* Enhanced fog: the haze colour and visibility of an aerial-perspective curve over the authored start, end and colour
 * (docs/video-and-graphics-options.md#enhanced-lighting). Before frag() in every program that uses BZ_SCENE_FOG_GLSL;
 * needs v_worldPos. */
#define BZ_ENHANCED_FOG_GLSL \
    BZ_LIGHTING_MODES_GLSL \
    BZ_ENHANCED_FOG_FUNCS

/* One depth/colour equation keeps terrain, models and alpha-composited shadows in the same fog. Both modes keep the
 * form mix(haze, col, visibility) with haze and visibility independent of col: a shadow splat, drawn black after the
 * terrain, then lands on exactly the shadowed terrain's fogged colour. */
#define BZ_SCENE_FOG_GLSL \
    "  if (u_fogEnable) {\n" \
    "    float fogRange = u_fogParams.y - u_fogParams.x;\n" \
    "    float depth = gl_FragCoord.z / gl_FragCoord.w;\n" \
    "    float fogFactor = abs(fogRange) > 0.0001 ?\n" \
    "      clamp((u_fogParams.y - depth) / fogRange, 0.0, 1.0) :\n" \
    "      (depth <= u_fogParams.x ? 1.0 : 0.0);\n" \
    "    vec3 haze = u_fogColor;\n" \
    "    if (u_lightMode == LIGHTING_ENHANCED) {\n" \
    "      fogFactor = enh_fog_visibility(depth, u_fogParams);\n" \
    "      haze = enh_fog_color(u_fogColor, normalize(v_worldPos - u_eye), u_toSun, u_sunColor);\n" \
    "    }\n" \
    "    col.rgb = mix(haze, col.rgb, fogFactor);\n" \
    "  }\n"

/* Built-in renderer programs (descriptors live in r_shader.c). */
extern const shader_desc_t sd_unlit;        /* UI / unlit sprite */
extern const shader_desc_t sd_minimap;      /* circular alpha mask */
extern const shader_desc_t sd_splat;        /* crop edges to [0,1] */
extern const shader_desc_t sd_shadow_splat; /* black silhouette with texture alpha */
extern const shader_desc_t sd_commandbutton;/* edge glow + generic clockwise radial shade */
extern const shader_desc_t sd_minimap_fog;  /* fog-of-war overlay with y-flip */
extern const shader_desc_t sd_default;      /* ground/world per-vertex lighting */
extern const shader_desc_t sd_model;        /* shared skinned model (MDX/M2/M3) */
cstring_t R_ShaderDefines(bool instancing);

typedef struct { uint32_t requests, binds; } shaderBindStats_t;
void R_ResetShaderBinding(bool cache);
shaderBindStats_t R_GetShaderBindStats(void);

#define R_GLSL_STR(x) #x
#define R_GLSL_INT(x) R_GLSL_STR(x) /* expands a C integer macro into GLSL source text */

/* u_shadowMode of the default and model programs: what this draw does with the shadow texture on unit 1, the
 * real-time depth map or (terrain in classic mode) the map's baked shadows. Off for portraits and UI. */
#define BZ_SHADOW_NONE 0 // shadowMode value; draw ignores the depth map
#define BZ_SHADOW_RECEIVE 1 // shadowMode value; colour pass removes the occluded part of the first directional light
#define BZ_SHADOW_CAST 2 // shadowMode value; depth pass: only depth and the alpha-key cutout matter
#define BZ_SHADOW_BAKED 3 // shadowMode value (terrain only); darken by the baked map's alpha on unit 1 at v_texcoord2

/* Shared comparison/PCF contract; callers supply the shadow sampler (unit 1) and light-space position.
 * 3x3 nearest taps: GLES 3 cannot linearly filter depth textures, and GLSL 1.20 has no textureSize. */
#define BZ_SHADOW_GLSL \
    "const int SHADOW_RECEIVE = " R_GLSL_INT(BZ_SHADOW_RECEIVE) ";\n" \
    "const int SHADOW_CAST = " R_GLSL_INT(BZ_SHADOW_CAST) ";\n" \
    "const int SHADOW_BAKED = " R_GLSL_INT(BZ_SHADOW_BAKED) ";\n" \
    "float shadow_visibility(sampler2D depths, vec4 lightpos) {\n" \
    "    vec3 p = lightpos.xyz / lightpos.w * 0.5 + 0.5;\n" \
    "    if (any(lessThan(p, vec3(0.0))) || any(greaterThan(p, vec3(1.0)))) return 1.0;\n" \
    "    float texel = 1.0 / " R_GLSL_INT(SHADOW_TEXSIZE) ".0;\n" \
    "    float lit = 0.0;\n" \
    "    for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++)\n" \
    "        lit += step(p.z - 0.0005, texture(depths, p.xy + vec2(float(x), float(y)) * texel).r);\n" \
    "    return lit / 9.0;\n" \
    "}\n"

typedef enum {
    R_MODEL_LIGHT_OMNI,
    R_MODEL_LIGHT_DIRECT,
    R_MODEL_LIGHT_AMBIENT,
} RMODELLIGHTTYPE;

typedef struct rmodellight_s {
    vec3_t pos, dir, color, ambient;
    float atten_start, intensity, ambient_intensity;
    RMODELLIGHTTYPE type;
} rModelLight_t;



typedef struct modelLighting_s {
    rModelLight_t lights[BZ_MODEL_LIGHT_MAX];
    vec3_t ambient;
    uint32_t count;
} modelLighting_t;






/* Translate semantic fixed-pipeline-style state into the private shader mat4 schema. */
static inline void R_PackModelLighting(mat4_t *out, modelLighting_t const *in) {
    FOR_LOOP(i, in->count) {
        rModelLight_t const *light = &in->lights[i];
        out[i] = (mat4_t){ .v = {
            light->pos.x, light->pos.y, light->pos.z, (float)light->type,
            -light->dir.x, -light->dir.y, -light->dir.z, light->atten_start,
            light->color.x, light->color.y, light->color.z, light->intensity,
            light->ambient.x, light->ambient.y, light->ambient.z, light->ambient_intensity,
        }};
    }
    float ambient[3] = { in->ambient.x, in->ambient.y, in->ambient.z };
    FOR_LOOP(i, 3) out[0].v[12 + i] = out[0].v[12 + i] * out[0].v[15] + ambient[i];
    out[0].v[15] = 1.0f;
}


static inline environLight_t R_EnvironLightFromModel(rModelLight_t const *in) {
    if (!in) return (environLight_t){0};
    return (environLight_t){
        .dir = in->dir, .color = in->color, .ambient = in->ambient,
        .intensity = in->intensity, .ambient_intensity = in->ambient_intensity,
        .type = (uint32_t)in->type, .valid = true,
    };
}

static inline bool R_LightingFromEnviron(environLight_t const *in, modelLighting_t *out) {
    if (!out) return false;
    *out = (modelLighting_t){0};
    if (!in || !in->valid) return false;
    out->count = 1;
    out->lights[0] = (rModelLight_t){
        .dir = in->dir, .color = in->color, .ambient = in->ambient,
        .intensity = in->intensity, .ambient_intensity = in->ambient_intensity,
        .type = (RMODELLIGHTTYPE)in->type,
    };
    return true;
}

void R_SetDefaultLighting(defaultProg_t *shader, modelLighting_t const *lighting);
void R_SetModelLighting(modelProg_t *shader, modelLighting_t const *lighting);

#endif
