//
// Modified by Claude Opus 5.6 on 2026-12-23.
//
#include <desc_time.glsl>
#include <desc_iteration.glsl>
#include <desc_palette.glsl>
#include <enums.glsl>
#include <utils_iteration.glsl>

#ifndef UTILS_PALETTE_INCLUDE
#define UTILS_PALETTE_INCLUDE

// 3 x 3 pixels around the pixel are used to determine how fast the iteration is changed
#define PALETTE_RATE_SAMPLES 15
// greater than all rates
const float PALETTE_RATE_UNAVAILABLE = 1e9;

// The rank of the iteration in the image, 0 to 1. Same as IterationDistribution::getRank() of the CPU
// first, count : the range of the table in palette_ranks
double palette_get_rank(double iteration, uint first, uint count) {
    // index of the first point which is greater than the iteration
    uint begin = first;
    uint end = first + count;
    while (begin < end) {
        uint mid = (begin + end) / 2;
        if (iteration_info_settings.palette_ranks[mid].x > iteration) {
            end = mid;
        } else {
            begin = mid + 1;
        }
    }
    if (begin == first) return iteration_info_settings.palette_ranks[first].y;
    if (begin == first + count) return iteration_info_settings.palette_ranks[begin - 1].y;

    dvec2 a = iteration_info_settings.palette_ranks[begin - 1];
    dvec2 b = iteration_info_settings.palette_ranks[begin];
    // the first point is extremely far, so the difference from it is not precise
    dvec2 base = begin == first + 1 ? b : a;
    return base.y + (b.y - a.y) * ((iteration - base.x) / (b.x - a.x));
}

// position : the position in the layer, the colors are repeated every 1
vec4 palette_get_layer_color(uint layer, double position) {
    uint size = palette_settings.layers[layer].color_count;
    uint first = palette_settings.layers[layer].color_offset;
    double palette_offset_ratio = mod(position, 1);
    double palette_offset = palette_offset_ratio * double(size);
    float palette_offset_decimal = float(mod(palette_offset, 1));

    // the ratio can be rounded up to 1
    uint cpl = uint(palette_offset_ratio * size) % size;
    uint npl = (cpl + 1) % size;

    vec4 cc = palette_settings.palette[first + cpl];
    vec4 nc = palette_settings.palette[first + npl];

    return cc * (1 - palette_offset_decimal) + nc * (palette_offset_decimal);
}

// Whether the gradient of each pixel determines the strength of the layers
bool palette_is_rate_used() {
    return palette_settings.faded_by_pixel == 1 && is_modular_available(IMC_SLOPE);
}

// The points are on the spiral of the golden angle. If they are on a grid, a single outlier is copied as a grid.
// index : 0 to PALETTE_RATE_SAMPLES - 1, 0 is the center
ivec2 palette_get_rate_offset(uint index) {
    const float GOLDEN_ANGLE = 2.3999632;
    float radius = max(float(iteration_info_settings.extent.y) / 288, 2) * sqrt(float(index) / (PALETTE_RATE_SAMPLES - 1));
    return ivec2(round(radius * vec2(cos(index * GOLDEN_ANGLE), sin(index * GOLDEN_ANGLE))));
}

float palette_get_median(float a, float b, float c) {
    return max(min(a, b), min(max(a, b), c));
}

// log10 of the difference between the adjacent pixels
float palette_get_log_rate(vec2 encoded_gradient) {
    const float MIN_LOG_RATE = -6;// the gradient of the local extremum is 0
    vec2 encoded = abs(encoded_gradient);
    float log_max = max(encoded.x, encoded.y);
    float ratio = length(vec2(exp10_difference(encoded.x, log_max), exp10_difference(encoded.y, log_max)));
    // the total weight of the gradient is 8
    return max(log_max + log(max(ratio, 1e-30) / 8) / float(LN10), MIN_LOG_RATE);
}

// The average around the pixel, or PALETTE_RATE_UNAVAILABLE if the pixel has no gradient.
// gradients : the encoded gradients of palette_get_rate_offset()
// scale : how much the map is magnified
float palette_get_log_rate(vec2 gradients[PALETTE_RATE_SAMPLES], float scale) {
    vec2 center = gradients[0];
    if (!is_gradient_computed(center)) return PALETTE_RATE_UNAVAILABLE;

    float rates[PALETTE_RATE_SAMPLES];
    for (uint i = 0; i < PALETTE_RATE_SAMPLES; ++i) {
        rates[i] = palette_get_log_rate(is_gradient_computed(gradients[i]) ? gradients[i] : center);
    }
    // the median of 5 medians, each of them is from 3 points which are far from each other
    float v[5];
    for (uint i = 0; i < 5; ++i) {
        v[i] = palette_get_median(rates[i], rates[i + 5], rates[i + 10]);
    }
    float low = max(min(v[0], v[1]), min(v[2], v[3]));
    float high = min(max(v[0], v[1]), max(v[2], v[3]));
    float median = palette_get_median(low, high, v[4]);

    // the difference from the pixel which reached the maximum iteration is extremely large, so it is limited
    const float MAX_DEVIATION = 3;
    float sum = 0;
    float weight_sum = 0;
    for (uint i = 0; i < PALETTE_RATE_SAMPLES; ++i) {
        // the normal distribution, the standard deviation is 0.6 times the radius
        float weight = exp(-float(i) / (PALETTE_RATE_SAMPLES - 1) / 0.72);
        sum += clamp(rates[i], median - MAX_DEVIATION, median + MAX_DEVIATION) * weight;
        weight_sum += weight;
    }
    return sum / weight_sum - log(scale) / float(LN10);
}

uint palette_get_group_channel(uint group) {
    return group == 0 ? IMC_PALETTE : IMC_PALETTE_GROUP + group - 1;
}

// the number of the groups which require their own modular iterations
uint palette_get_group_count() {
    return is_auto_interval_used(IMC_PALETTE) ? 1 : palette_settings.layers[palette_settings.layer_count - 1].group + 1;
}

// How many times the shortest period of the palette is repeated until the iteration, without the animation. The whole
// cycles of the longest period of the group can be removed.
// channel : IMC_PALETTE, IMC_NEXT_PALETTE or the group, modular_iteration must be the value of this channel
// group_length : the modular length of the channel, if the manual interval is used
double palette_get_ratio(uint channel, double log_iteration, double modular_iteration, double group_length) {
    bool next = channel == IMC_NEXT_PALETTE;
    bool use_auto = is_auto_interval_used(channel);
    bool use_modular = is_modular_matched(channel, palette_settings.coloring, group_length);

    double iteration = use_modular ? modular_iteration : convert_iteration(log_iteration, palette_settings.coloring);

    switch (use_modular ? SICM_NORMAL : palette_settings.single_coloring) {
        case SICM_NONE:
            iteration = iteration - mod(iteration, 1);
            break;
        case SICM_NORMAL:
            break;
        case SICM_REVERSED:
            iteration = iteration + 1 - 2 * mod(iteration, 1);
            break;
    }

    // the values of the points are not comparable if they are generated by the other settings
    uint points = next ? iteration_info_settings.next_palette_rank_points : iteration_info_settings.palette_rank_points;
    if (use_auto && points > 0 && (iteration_info_settings.palette_rank_modular == 1) == use_modular) {
        return palette_get_rank(iteration, next ? PALETTE_RANK_COUNT : 0, points) * iteration_info_settings.palette_rank_cycles;
    }
    if (use_auto) {
        double start = get_auto_start(channel, palette_settings.coloring, use_modular);
        if (palette_settings.single_coloring != SICM_NORMAL) start = floor(start);
        AutoInterval auto_interval = iteration_info_settings.auto_intervals[channel];
        return get_auto_difference(channel, iteration, start, use_modular) / auto_interval.len + auto_interval.phase;
    }
    return iteration / double(palette_settings.interval);
}

// log10 of how many times the shortest period is repeated between the adjacent pixels
float palette_get_log_cycles(uint channel, double log_iteration, float log_rate) {
    double interval = is_auto_interval_used(channel) ? iteration_info_settings.auto_intervals[channel].len : double(palette_settings.interval);
    float log_cycles = log_rate - float(log10(interval));
    switch (palette_settings.coloring) {
        case ICM_SQUARE_ROOT:
            // d(sqrt(n)) = dn / (2 * sqrt(n))
            return log_cycles - float(log_iteration) / 2 - log(2) / float(LN10);
        case ICM_LOG:
            // d(log10(n)) = dn / (n * ln(10))
            return log_cycles - float(log_iteration) - log(float(LN10)) / float(LN10);
    }
    return log_cycles;
}

// The strength which is determined by the pixel. The layer is transparent if it is almost a single color, but it hides the
// lower layer if that is only noise.
// log_cycles : the result of palette_get_log_cycles()
float palette_get_layer_strength(uint layer, float log_cycles) {
    if (layer == 0) return 1;
    // 0 if it is repeated less than 0.1 times in 1/10 of the height, 1 if it is repeated 1 or more times
    float log_length = log(float(iteration_info_settings.extent.y) / 10) / float(LN10);
    float visible = smoothstep(-1, 0, log_cycles - palette_settings.layers[layer].log_period + log_length);
    // 1 if the lower one is repeated less than 1/8 times between the adjacent pixels, 0 if it is 1/2 or more times
    float resolved = 1 - smoothstep(-0.90309, -0.30103, log_cycles - palette_settings.layers[layer - 1].log_period);
    return 1 - (1 - palette_settings.layers[layer].opacity * visible) * resolved;
}

// Mixes the layers from the longest period, until the lower layers are completely hidden.
// channel : IMC_PALETTE or IMC_NEXT_PALETTE, the strengths of the layers are different
// modular_iterations : the values of the groups, only the first one is used by the automatic interval
// log_rate : the result of palette_get_log_rate(). All pixels have the same strengths if it is PALETTE_RATE_UNAVAILABLE
// animation : how many times the shortest period is moved by the animation
vec4 palette_get_color_at(uint channel, double log_iteration, double modular_iterations[PALETTE_GROUP_COUNT], float log_rate, double animation) {
    uint count = palette_settings.layer_count;
    uint first = channel == IMC_NEXT_PALETTE ? PALETTE_LAYER_COUNT : 0;
    bool use_auto = is_auto_interval_used(channel);
    bool use_rate = log_rate < PALETTE_RATE_UNAVAILABLE;
    float log_cycles = use_rate ? palette_get_log_cycles(channel, log_iteration, log_rate) : 0;
    uint current_group = PALETTE_GROUP_COUNT;
    double ratio = 0;

    float remained = 1;// the weight of the lower layers
    float square_sum = 0;// of the weights
    vec3 color = vec3(0);
    vec3 average = vec3(0);
    for (uint k = 0; k < count && remained > 0; ++k) {
        uint i = count - 1 - k;
        float strength = use_rate ? palette_get_layer_strength(i, log_cycles) : iteration_info_settings.palette_strengths[(first + i) / 4][i % 4];
        if (strength > 0) {
            PaletteLayer layer = palette_settings.layers[i];
            uint group = use_auto ? 0 : layer.group;
            if (group != current_group) {
                current_group = group;
                ratio = palette_get_ratio(group == 0 ? channel : palette_get_group_channel(group), log_iteration, modular_iterations[group], layer.group_length);
            }
            vec4 top = palette_get_layer_color(i, (ratio - animation * double(layer.animation_ratio)) / layer.period + layer.offset);
            float weight = remained * strength * top.a;
            // the background of the lowest layer is black, and it is a part of the layer
            float total = i == 0 ? remained : weight;
            color += weight * top.rgb;
            average += (i == 0 ? remained * layer.average_color.a : weight) * layer.average_color.rgb;
            square_sum += total * total;
            remained -= weight;
        }
    }
    // The contrast of the average of the unrelated colors is multiplied by sqrt(square_sum), so it is restored.
    if (square_sum < 1) {
        vec3 restored = average + (color - average) / sqrt(square_sum);
        color = clamp(restored, min(color, 0), max(color, 1));
    }
    return vec4(color, 1);
}

// modular_iterations, next_modular_iteration : the remainder of the iteration divided by the modular length. Single coloring method is already applied.
// log_rate : see palette_get_color_at()
vec4 palette_get_color(double log_iteration, double modular_iterations[PALETTE_GROUP_COUNT], double next_modular_iteration, float log_rate) {

    if (log_iteration == 0 || log_iteration >= iteration_info_settings.log_max_value) {
        return palette_settings.interior;
    }

    // the rank has no interval, so the speed is the same as the manual interval
    bool use_interval = is_auto_interval_used(IMC_PALETTE) && iteration_info_settings.palette_rank_points == 0;
    double speed_interval = use_interval ? iteration_info_settings.auto_intervals[IMC_PALETTE].len : double(palette_settings.interval);
    double animation = double(time_settings.time * palette_settings.animation_speed / speed_interval);

    vec4 color = palette_get_color_at(IMC_PALETTE, log_iteration, modular_iterations, log_rate, animation);
    // the colors are mixed instead of the ratios, because all colors between them would be displayed
    float next_ratio = float(iteration_info_settings.next_palette_ratio);
    if (next_ratio > 0 && is_auto_interval_used(IMC_NEXT_PALETTE)) {
        color = mix(color, palette_get_color_at(IMC_NEXT_PALETTE, log_iteration, double[PALETTE_GROUP_COUNT](next_modular_iteration, 0, 0, 0), log_rate, animation), next_ratio);
    }
    return color;
}

vec4 palette_get_color(double log_iteration, ivec2 iter_coord) {
    double modular_iterations[PALETTE_GROUP_COUNT] = double[PALETTE_GROUP_COUNT](0, 0, 0, 0);
    uint count = palette_get_group_count();
    for (uint i = 0; i < count; ++i) {
        modular_iterations[i] = get_modular_iteration(palette_get_group_channel(i), iter_coord);
    }
    float log_rate = PALETTE_RATE_UNAVAILABLE;
    if (palette_is_rate_used()) {
        vec2 gradients[PALETTE_RATE_SAMPLES];
        for (uint i = 0; i < PALETTE_RATE_SAMPLES; ++i) {
            gradients[i] = unpack_gradient(get_modular_iteration(IMC_SLOPE, iter_coord, palette_get_rate_offset(i)));
        }
        log_rate = palette_get_log_rate(gradients, 1);
    }
    return palette_get_color(log_iteration, modular_iterations, 0, log_rate);
}

#endif