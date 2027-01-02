#ifndef r_enhanced_surface_h
#define r_enhanced_surface_h

#include "renderer/r_enhanced.h"

/* A model layer with maps of its own (modelState_t.materialMaps), in every lighting: the team's colour shows through by
 * the ORM map's alpha, and what glows adds its light. */
#define BZ_MAP_OCCLUSION_GLSL \
    "float map_occlusion(vec2 uv) { return 1.0 - u_occlusion * (1.0 - texture(u_orm, uv).r); }\n"
#define BZ_MATERIAL_MAPS_GLSL \
    "vec3 map_tint(vec2 uv) {\n" \
    "  return mix(vec3(1.0), texture(u_team, vec2(0.5)).rgb, texture(u_orm, uv).a) * map_occlusion(uv);\n" \
    "}\n" \
    "vec3 map_glow(vec2 uv) { return texture(u_emissiveMap, uv).rgb * u_emissive; }\n"

/* Enhanced lights such a layer with normal, roughness and metal per texel. Metal has no colour of
 * its own but what it mirrors, a bright sky over dark ground as strong as the light there. */
#define BZ_ENHANCED_SURFACE_GLSL(MAX) \
    "vec3 enh_mapped_normal(vec3 n, vec3 worldPos, vec2 uv, vec2 slope) {\n" \
    "  vec3 dpx = dFdx(worldPos), dpy = dFdy(worldPos);\n" \
    "  vec2 dux = dFdx(uv), duy = dFdy(uv);\n" \
    "  vec3 px = cross(n, dpx), py = cross(dpy, n);\n" \
    "  vec3 t = py * dux.x + px * duy.x, b = py * dux.y + px * duy.y;\n" \
    "  float size = max(dot(t, t), dot(b, b));\n" \
    "  if (size < 1.0e-12) return n;\n" \
    "  float z = sqrt(max(1.0 - dot(slope, slope), 0.05));\n" \
    "  return normalize((t * slope.x + b * slope.y) * (sign(dot(dpx, py)) / sqrt(size)) + n * z);\n" \
    "}\n" \
    "vec3 enh_surface(vec3 albedo, vec3 n, vec3 worldPos, vec3 viewDir, vec3 irradiance, float shadow, float rough,\n" \
    "                 float metal) {\n" \
    "  vec3 base = albedo * albedo;\n" \
    "  vec3 f0 = mix(vec3(0.04), base, metal);\n" \
    "  float a = max(rough * rough, 0.06), a2 = a * a;\n" \
    "  vec3 spec = vec3(0.0);\n" \
    "  for (int i = 0; i < " R_GLSL_INT(MAX) "; ++i) {\n" \
    "    if (i >= u_lightCount) break;\n" \
    "    mat4 light = u_lights[i];\n" \
    "    int type = int(light[0].w + 0.5);\n" \
    "    vec3 l, radiance;\n" \
    "    if (type == ENH_LIGHT_DIRECT) {\n" \
    "      l = normalize(-light[1].xyz);\n" \
    "      radiance = max(light[2].rgb * light[2].a, 0.0);\n" \
    "      radiance *= radiance * (i == 0 ? shadow : 1.0);\n" \
    "    } else if (type == ENH_LIGHT_OMNI) {\n" \
    "      vec3 delta = light[0].xyz - worldPos;\n" \
    "      l = delta / max(length(delta), ENH_TINY);\n" \
    "      float cut = max(-light[3].a, 0.0);\n" \
    "      float atten = " BZ_OMNI_ATTEN_GLSL("dot(delta, delta)") ";\n" \
    "      radiance = max(light[2].rgb, 0.0) * (max(atten - cut, 0.0) / (1.0 - cut));\n" \
    "    } else continue;\n" \
    "    vec3 h = normalize(l - viewDir + vec3(0.0, 0.0, ENH_TINY));\n" \
    "    float ndl = max(dot(n, l), 0.0), ndh = max(dot(n, h), 0.0), ldh = max(dot(l, h), 0.1);\n" \
    "    float d = ndh * ndh * (a2 - 1.0) + 1.0;\n" \
    "    float lobe = min(a2 / (d * d) / (4.0 * max(ldh * ldh, 0.1) * (rough + 0.5)), 8.0);\n" \
    "    vec3 fresnel = f0 + (1.0 - f0) * pow(1.0 - ldh, 5.0);\n" \
    "    spec += radiance * fresnel * (lobe * ndl);\n" \
    "  }\n" \
    "  vec3 mirror = reflect(viewDir, n);\n" \
    "  float blur = mix(0.15, 1.0, rough);\n" \
    "  float sky = mix(0.35, 1.7, smoothstep(-blur, blur, mirror.z - 0.2));\n" \
    "  float edge = pow(1.0 - max(dot(n, -viewDir), 0.0), 5.0) * (1.0 - rough);\n" \
    "  vec3 ambient = irradiance * (f0 * metal * sky + edge * 0.5 * sky);\n" \
    "  return enh_tone((base * irradiance * (1.0 - metal) + ambient + spec) * ENH_EXPOSURE);\n" \
    "}\n" \
    "vec3 enh_mapped_color(vec3 albedo, vec3 n, vec3 worldPos, vec3 viewDir, vec2 uv, float shadow,\n" \
    "                      out vec3 light) {\n" \
    "  vec2 rough = texture(u_orm, uv).gb, slope = texture(u_normals, uv).rg * 2.0 - 1.0;\n" \
    "  vec3 bump = enh_mapped_normal(n, worldPos, uv, vec2(slope.x, -slope.y));\n" \
    "  light = enh_lighting(bump, worldPos, shadow);\n" \
    "  return enh_surface(albedo, bump, worldPos, viewDir, light, shadow, rough.x, rough.y);\n" \
    "}\n"

/* Water of a flat colour whose waves are a normal map (SURFACE_WAVES), shaded by enh_water. Two copies of the map of
 * different size drift across each other, laid on the world so that no tile shows. enh_wave_crest stands in for the
 * painted highlights enh_water reads: 1 is a mean texel, more a slope toward the sun or one that mirrors it. */
#define BZ_ENHANCED_WAVES_GLSL \
    "const float ENH_WAVE_PERIOD = " R_GLSL_INT(BZ_WAVE_PERIOD) ".0;\n" \
    "const float ENH_WAVE_FINE = 420.0;\n" /* world units of the small copy: about three tiles */ \
    "const float ENH_WAVE_WIDE = 1130.0;\n" /* of the large one, not a multiple of it, so the sum never repeats */ \
    "const float ENH_WAVE_SLOPE = 2.2;\n" /* the map is shallow, +-0.2; this makes ripples of +-0.4 */ \
    "const float ENH_WAVE_MIRROR = 0.5;\n" /* share of enh_water's sky, which is tuned on darker, painted frames */ \
    "vec3 enh_waves(vec2 at) {\n" \
    "  float t = u_waveTime / ENH_WAVE_PERIOD;\n" /* whole tiles in a period, so that the wrap does not show */ \
    "  vec2 a = texture(u_normals, at / ENH_WAVE_FINE + vec2(4.0, 3.0) * t).rg * 2.0 - 1.0;\n" \
    "  vec2 b = texture(u_normals, at.yx / ENH_WAVE_WIDE + vec2(-2.0, 1.0) * t).gr * 2.0 - 1.0;\n" \
    "  return normalize(vec3((a + b) * ENH_WAVE_SLOPE, 1.0));\n" \
    "}\n" \
    "float enh_wave_crest(vec3 wave, vec3 viewDir, vec3 toSun) {\n" \
    "  float glint = pow(max(dot(wave, normalize(toSun - viewDir)), 0.0), 60.0);\n" \
    "  return 1.0 + 0.5 * dot(wave.xy, toSun.xy) + 0.2 * glint;\n" \
    "}\n"

#endif
