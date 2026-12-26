//
// Modified by Claude Opus 5.6 on 2026-12-26.
//
#include <desc_fractal_surface.glsl>
#include <desc_edge_glow.glsl>
#include <desc_iteration.glsl>
#include <desc_time.glsl>
#include <common.glsl>
#include <utils_iteration.glsl>
#include <utils_grayscale.glsl>

#ifndef UTILS_FRACTAL_SURFACE_INCLUDE
#define UTILS_FRACTAL_SURFACE_INCLUDE


// The difference of the iterations divided by len, the automatic interval. 0 if it is not used.
vec2 get_gradient(ivec2 iter_coord, double len) {
    bool is_auto = len > 0;
    // the height of the whole image will be the same as the depth
    if (!is_auto) len = 1.0lf;

    if (is_modular_available(IMC_SLOPE)) {
        vec2 encoded = unpack_gradient(get_modular_iteration(IMC_SLOPE, iter_coord));
        if (is_gradient_computed(encoded)) {
            // the slope is already vertical if the interval is much shorter than the unit
            const double MIN_LOG_LENGTH = -30;
            double log_interval = is_auto ? log10(len) : 0.0lf;
            float log_len = float(max(log_interval - iteration_info_settings.log_unit, MIN_LOG_LENGTH));
            return sign(encoded) * vec2(exp10_difference(abs(encoded.x), log_len), exp10_difference(abs(encoded.y), log_len));
        }
    }
    // clamped before the conversion, to avoid the overflow of float
    return vec2(clamp(get_log_gradient(iter_coord) / len, -1e30lf, 1e30lf));
}

vec3 get_normal(
    ivec2 iter_coord, float m
) {
    // the gradient is expensive, so it is skipped if it does not affect the normal
    vec2 gradient = vec2(0);
    if (m != 0) gradient = get_gradient(iter_coord, iteration_info_settings.auto_intervals[IMC_SLOPE].len);
    float multiplier = float(iteration_info_settings.extent.x) / 1280.0 * m;

    // clamped to avoid the overflow of normalize()
    float dzDx = clamp(gradient.x * multiplier, -1e18, 1e18);
    float dzDy = clamp(gradient.y * multiplier, -1e18, 1e18);

    vec2 uv = vec2(iter_coord) / vec2(iteration_info_settings.extent) + surface_settings.wave_offset;
    float t = float(time_settings.time);
    float wave_frequency = surface_settings.wave_frequency;
    float wave_speed = surface_settings.wave_speed;
    float wave_strength = surface_settings.wave_strength;
    float w1 = sin(dot(wave_frequency * uv, vec2(31.7, 12.3)) + sin(t * 1.7) * wave_speed * 1.11);
    float w2 = cos(dot(wave_frequency * uv, vec2(-18.4, 27.1)) + cos(t * 1.1) * wave_speed * 1.64);
    float w3 = sin(dot(wave_frequency * uv, vec2(42.1, -9.7)) + sin(t * 0.8) * wave_speed * 1.04);
    float w4 = cos(dot(wave_frequency * uv, vec2(-11.8, -35.2)) + cos(t * 1.4) * wave_speed * 2.11);

    float waveX = w1 * 0.12524 * sin(t * 1.05999) + w2 * 0.29965 * cos(t * 1.45154) + w3 * 0.35184 * sin(t * 1.73279) + w4 * 0.20245 * cos(t * 1.00153);
    float waveY = w1 * 0.13623 * cos(t * 1.60687) + w2 * 0.40775 * sin(t * 1.22541) + w3 * 0.22831 * cos(t * 1.32125) + w4 * 0.38924 * sin(t * 1.10382);

    waveX *= wave_strength;
    waveY *= wave_strength;


    return normalize(vec3(-dzDx + waveX, -dzDy + waveY, 1.0));
}

float slope_get_shade(vec3 normal) {
    if (surface_settings.shadow_brightness >= 1 || surface_settings.depth == 0) {
        return 1;
    }

    float slope = acos(normal.z);
    float aspect = atan(normal.y, normal.x);

    float aRad = radians(surface_settings.light_azimuth);
    float zRad = radians(surface_settings.light_zenith);
    float shade = max(surface_settings.shadow_brightness, sin(zRad) * cos(slope) + cos(zRad) * sin(slope) * cos(aRad - aspect));
    return 1 - surface_settings.shadow_opacity * (1 - shade);
}


vec3 specular(vec3 normal){
    vec3 perspective = vec3(0.0, 0.0, -1.0);
    vec3 reflection_direction = reflect(perspective, normal);
    vec3 light = normalize(
        vec3(
        cos(radians(surface_settings.light_azimuth)) * cos(radians(surface_settings.light_zenith)),
        sin(radians(surface_settings.light_azimuth)) * cos(radians(surface_settings.light_zenith)),
        sin(radians(surface_settings.light_zenith)))
    );
    float specular = pow(max(dot(reflection_direction, light), 0.0), surface_settings.light_sharpness) * surface_settings.light_strength;
    return vec3(specular);
}

vec3 get_perspective(){
    return vec3(0.0, 0.0, -1.0);
}

void reflection_refraction_coord(vec3 normal, ivec2 iter_coord, out ivec2 reflection_coord, out ivec2 refraction_coord){

    vec3 perspective = get_perspective();
    vec3 reflection_direction = reflect(perspective, normal);
    vec3 refraction_direction = refract(perspective, normal, 1.0 / surface_settings.refraction_ratio);

    vec2 reflection_offset = reflection_direction.xy / max(abs(reflection_direction.z), 0.001);
    vec2 refraction_offset = refraction_direction.xy / max(abs(refraction_direction.z), 0.001);
    reflection_offset = clamp(reflection_offset, vec2(-1.0), vec2(1.0)) * vec2(iteration_info_settings.extent);
    refraction_offset = clamp(refraction_offset, vec2(-1.0), vec2(1.0)) * vec2(iteration_info_settings.extent);


    float distortion = surface_settings.distortion_strength;
    reflection_coord = iter_coord + ivec2(reflection_offset * distortion);
    refraction_coord = iter_coord + ivec2(refraction_offset * distortion);
    reflection_coord = clamp(reflection_coord, ivec2(0), ivec2(iteration_info_settings.extent) - ivec2(1));
    refraction_coord = clamp(refraction_coord, ivec2(0), ivec2(iteration_info_settings.extent) - ivec2(1));
}


// The brightness of the virtual studio in the direction of the reflection, 1 if the surface is flat.
// It has the bright ceiling, the dark floor and two lights.
float surface_get_studio(vec3 reflection_direction) {
    float azimuth = radians(surface_settings.light_azimuth);
    vec2 light = vec2(cos(azimuth), sin(azimuth));
    float height = dot(reflection_direction.xy, light);
    float roughness = surface_settings.metallic_roughness;

    float horizon = 0.15 + 0.85 * roughness;
    float width = 0.08 + 0.3 * roughness;
    float upper = (height - 0.55) / width;
    float lower = (height + 0.6) / width;
    float lights = (exp(-upper * upper) * 1.6 + exp(-lower * lower) * 0.6) * (1 - 0.6 * roughness);
    return mix(0.3, 1.7, smoothstep(-horizon, horizon, height)) + lights;
}

vec3 surface_get_metallic(vec3 color, vec3 normal) {
    if (surface_settings.metallic_strength <= 0) return color;
    return color * mix(1, surface_get_studio(reflect(get_perspective(), normal)), surface_settings.metallic_strength);
}

// The colors of the thin film, by the interference of the light reflected by both sides of it.
vec3 surface_get_iridescence(vec3 color, vec3 normal) {
    if (surface_settings.iridescence_strength <= 0) return color;

    const float REFRACTION_RATIO = 1.33;
    const vec3 WAVELENGTHS = vec3(650, 532, 450);// in nanometers, red, green and blue
    float azimuth = radians(surface_settings.light_azimuth);
    float tilt = dot(normal.xy, vec2(cos(azimuth), sin(azimuth)));
    float slope_squared = max(1 - normal.z * normal.z, 0);

    float thickness = surface_settings.iridescence_thickness * (1 + surface_settings.iridescence_variation * tilt);
    float distance = 2 * REFRACTION_RATIO * thickness * sqrt(1 - slope_squared / (REFRACTION_RATIO * REFRACTION_RATIO));
    vec3 wave = sin(float(PI) * distance / WAVELENGTHS);
    vec3 film = wave * wave;

    // only the color is changed, the brightness is preserved
    vec3 target = film * grayscale(color) / max(grayscale(film), 0.2);
    return mix(color, target, min(surface_settings.iridescence_strength * sqrt(slope_squared), 1));
}

// The light of the steep slope, regardless of the surface.
vec3 edge_glow_get_color(ivec2 iter_coord) {
    if (edge_glow_settings.strength <= 0 || edge_glow_settings.depth == 0) return vec3(0);

    vec2 gradient = get_gradient(iter_coord, iteration_info_settings.edge_glow_length);
    float multiplier = float(iteration_info_settings.extent.x) / 1280.0 * edge_glow_settings.depth;
    // clamped to avoid the overflow
    float t = min(max(abs(gradient.x), abs(gradient.y)) * abs(multiplier), 1e18);
    if (t < 1e18) t = length(gradient * multiplier);
    float slope = t / sqrt(1 + t * t);// sine of the angle
    return edge_glow_settings.color * edge_glow_settings.strength * pow(slope, edge_glow_settings.sharpness);
}

vec3 surface_get_color(sampler2D canvas, ivec2 coord, vec3 normal) {
    vec3 color = texelFetch(canvas, coord, 0).rgb;
    if (surface_settings.depth != 0) {
        color = surface_get_metallic(color, normal);
        color = surface_get_iridescence(color, normal);
    }
    return color * slope_get_shade(normal) + specular(normal) + edge_glow_get_color(coord);
}


vec3 surface_get_shade(sampler2D canvas, ivec2 iter_coord)
{

    vec3 normal = get_normal(iter_coord, surface_settings.depth);
    ivec2 reflection_coord;
    ivec2 refraction_coord;

    reflection_refraction_coord(normal, iter_coord, reflection_coord, refraction_coord);

    // the normal is expensive, so it must be reused if the image is not distorted
    vec3 reflection_normal = normal;
    vec3 refraction_normal = normal;
    if (reflection_coord != iter_coord) reflection_normal = get_normal(reflection_coord, surface_settings.depth);
    if (refraction_coord != iter_coord) refraction_normal = get_normal(refraction_coord, surface_settings.depth);

    vec3 reflection = surface_get_color(canvas, reflection_coord, reflection_normal);
    vec3 refraction = surface_get_color(canvas, refraction_coord, refraction_normal);
    float cosTheta = max(dot(-get_perspective(), normal), 0.0);
    float reflection_ratio = surface_settings.reflection_ratio;
    float fresnel = reflection_ratio + (1.0 - reflection_ratio) * pow(1.0 - cosTheta, 5.0);

    vec3 color = mix(
        refraction,
        reflection,
        fresnel
    );

    return color;
}


#endif