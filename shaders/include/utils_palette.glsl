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

// Same as PALETTE_CENTER_RADIUS of the CPU
#define PALETTE_CENTER_RADIUS 0.25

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

// The difference between the adjacent pixels is multiplied by this, which is proportional to the distance from the center.
// If the image is zoomed in 2 times, the difference is halved but the distance is doubled, so the same point has the same
// colors. It is not less than 1, otherwise the periods which are only noise are displayed near the center.
float palette_get_center_weight(ivec2 iter_coord, ivec2 offset) {
    vec2 extent = vec2(iteration_info_settings.extent);
    float radius = max(extent.x, extent.y) * PALETTE_CENTER_RADIUS;

    return max(length(vec2(iter_coord + ivec2(offset.x, -offset.y)) + 0.5 - extent / 2) / radius, 1);
}

// The center weight of the corner of the image
float palette_get_max_center_weight() {
    vec2 extent = vec2(iteration_info_settings.extent);
    return length(extent) / 2 / (max(extent.x, extent.y) * PALETTE_CENTER_RADIUS);
}

// The radius of the area around the pixel at the corner of the image. Same as calcRateRadius() of the CPU
float palette_get_rate_radius() {
    return max(float(iteration_info_settings.extent.y) / 288, 2);
}

// The points are on the spiral of the golden angle. If they are on a grid, a single outlier is copied as a grid.
// index : 0 to PALETTE_RATE_SAMPLES - 1, 0 is the center
// weight : the result of palette_get_center_weight(). The spiral covers the same area after the image is zoomed. It is the
// largest at the corner and divided toward the center, because the points are too sparse if it is multiplied outward
ivec2 palette_get_rate_offset(uint index, float weight) {
    const float GOLDEN_ANGLE = 2.3999632;
    float radius = palette_get_rate_radius() * sqrt(float(index) / (PALETTE_RATE_SAMPLES - 1));
    radius *= weight / palette_get_max_center_weight();

    return ivec2(round(radius * vec2(cos(index * GOLDEN_ANGLE), sin(index * GOLDEN_ANGLE))));
}

float palette_get_median(float a, float b, float c) {
    return max(min(a, b), min(max(a, b), c));
}

// log10 of the difference between the adjacent pixels, the ratio to log_unit
float palette_get_log_rate(vec2 encoded_gradient) {
    const float MIN_LOG_RATE = -6;// the gradient of the local extremum is 0
    vec2 encoded = abs(encoded_gradient);
    float log_max = max(encoded.x, encoded.y);
    float ratio = length(vec2(exp10_difference(encoded.x, log_max), exp10_difference(encoded.y, log_max)));

    // the total weight of the gradient is 8
    return max(log_max + log(max(ratio, 1e-30) / 8) / float(LN10), MIN_LOG_RATE);
}

// The average around the pixel, same as calcAverageLogRate() of the CPU, or PALETTE_RATE_UNAVAILABLE if the pixel has no gradient.
// gradients : the encoded gradients of palette_get_rate_offset()
// weight : the result of palette_get_center_weight()
float palette_get_average_log_rate(vec2 gradients[PALETTE_RATE_SAMPLES], float weight) {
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
        float sample_weight = exp(-float(i) / (PALETTE_RATE_SAMPLES - 1) / 0.72);
        sum += clamp(rates[i], median - MAX_DEVIATION, median + MAX_DEVIATION) * sample_weight;
        weight_sum += sample_weight;
    }

    return sum / weight_sum + log(weight) / float(LN10);
}

// the modular length of the palette, if the manual interval is used. Same as ModularIterationKey::from() of the CPU
double palette_get_length() {
    return double(palette_settings.interval) * palette_settings.layers[palette_settings.layer_count - 1].period;
}

// How many times the shortest period of the palette is repeated until the iteration, without the animation. The whole
// cycles of the longest period can be removed.
// channel : IMC_PALETTE or IMC_NEXT_PALETTE, modular_iteration must be the value of this channel
double palette_get_ratio(uint channel, double log_iteration, double modular_iteration) {
    bool next = channel == IMC_NEXT_PALETTE;
    bool use_auto = is_auto_interval_used(channel);
    // the value of the picked periods is not the iteration
    bool use_modular = palette_settings.picked_by_pixel == 0 && is_modular_matched(channel, palette_settings.coloring, palette_get_length());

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

// log10 of the ratio between the same layers of the adjacent loops
double palette_get_log_loop() {
    PaletteLayer last = palette_settings.layers[palette_settings.layer_count - 1];
    return log10(last.period * last.next_multiplier);
}

// log10 of how many times the shortest period is repeated between the adjacent pixels
// picked : the shortest period of the first loop which is not skipped is used instead. Both of the logarithms are
// extremely large in the HNRE loop, so they must be subtracted before the conversion to float
float palette_get_log_cycles(uint channel, double log_iteration, float log_rate, bool picked) {
    double interval = is_auto_interval_used(channel) ? iteration_info_settings.auto_intervals[channel].len : double(palette_settings.interval);
    double log_unit = iteration_info_settings.log_unit - log10(interval);
    if (picked && iteration_info_settings.palette_skipped_loops > 0) log_unit -= iteration_info_settings.palette_skipped_loops * palette_get_log_loop();
    double log_cycles = double(log_rate) + log_unit;

    switch (palette_settings.coloring) {
        case ICM_SQUARE_ROOT:
            // d(sqrt(n)) = dn / (2 * sqrt(n))
            return float(log_cycles - log_iteration / 2) - log(2) / float(LN10);
        case ICM_LOG:
            // d(log10(n)) = dn / (n * ln(10))
            return float(log_cycles - log_iteration) - log(float(LN10)) / float(LN10);
    }

    return float(log_cycles);
}

// The single period of the palette.
struct PalettePeriod {
    uint layer;
    // The ratio to the first period of the pixel, used only if the periods are picked for each pixel. It is not greater
    // than PALETTE_PERIOD_RANGE, so the integer is enough
    uint ratio;
    // log10 of the ratio to the shortest period of the palette, except for the skipped loops
    float log_period;
};

bool palette_has_longer(uint layer) {
    return palette_settings.looped == 1 || layer + 1 < palette_settings.layer_count;
}

// used only if the periods are picked for each pixel
PalettePeriod palette_get_longer(PalettePeriod p) {
    uint multiplier = palette_settings.layers[p.layer].next_multiplier;
    return PalettePeriod((p.layer + 1) % palette_settings.layer_count, p.ratio * multiplier, p.log_period + log(float(multiplier)) / float(LN10));
}

// The layers are looped, and the longer one is always a multiple of the shorter one.
PalettePeriod palette_get_shorter(PalettePeriod p) {
    uint layer = (p.layer > 0 ? p.layer : palette_settings.layer_count) - 1;
    uint multiplier = palette_settings.layers[layer].next_multiplier;

    return PalettePeriod(layer, p.ratio / multiplier, p.log_period - log(float(multiplier)) / float(LN10));
}

// The ratio of the periods between the same layers of the adjacent loops.
double palette_get_loop_multiplier() {
    PaletteLayer last = palette_settings.layers[palette_settings.layer_count - 1];
    return last.period * last.next_multiplier;
}

// Finds the period from its index, which does not contain the skipped loops.
PalettePeriod palette_get_picked(uint index) {
    uint layer = index % palette_settings.layer_count;
    uint loops = index / palette_settings.layer_count;
    float log_period = palette_settings.layers[layer].log_period;

    if (loops > 0) {
        PaletteLayer last = palette_settings.layers[palette_settings.layer_count - 1];
        log_period += (last.log_period + log(float(last.next_multiplier)) / float(LN10)) * loops;
    }

    return PalettePeriod(layer, 1, log_period);
}

// Moves the shortest period by the animation, and returns how many times the period of palette_get_picked() is moved.
double palette_get_picked_animation(double animation, uint index, PalettePeriod p) {
    if (animation == 0) return 0;

    double result = animation / palette_settings.layers[p.layer].period;
    double loops = iteration_info_settings.palette_skipped_loops + index / palette_settings.layer_count;
    if (loops == 0) return result;

    double multiplier = palette_get_loop_multiplier();
    // it is not visible if the period is too long
    const double MIN_ANIMATION = 1e-9lf;
    for (uint i = 0; i < loops && abs(result) > MIN_ANIMATION; ++i) {
        result /= multiplier;
    }

    return result;
}

// log10 of how many times the period is repeated in the height of the image. Same as calcLogRepetition() of the CPU
// log_cycles - log_period : log10 of how many times the period is repeated between the adjacent pixels
float palette_get_log_repetition(float log_cycles, float log_period) {
    float log_height = log(float(iteration_info_settings.extent.y)) / float(LN10);

    return log_cycles - log_period + log_height;
}

// The strength which is determined by the pixel. The period covers the shorter ones if it is repeated enough times.
// log_cycles : the result of palette_get_log_cycles()
float palette_get_period_strength(PalettePeriod p, float log_cycles) {
    float opacity = palette_settings.layers[p.layer].opacity;
    float log_repetition = palette_get_log_repetition(log_cycles, p.log_period);

    // the shorter ones are completely hidden if it is 1. Same as isLowerHidden() of the CPU
    float lower_hidden = smoothstep(palette_settings.log_hidden_begin, palette_settings.log_hidden_end, log_repetition);

    // the period has its opacity if it is 1
    float higher_visible = smoothstep(palette_settings.log_visible_begin, palette_settings.log_visible_end, log_repetition);

    return mix(opacity * higher_visible, 1, lower_hidden);
}

// Mixes the periods from the longest one, until the shorter ones are completely hidden.
// channel : IMC_PALETTE or IMC_NEXT_PALETTE, the strengths of the layers are different
// modular_iteration : the value of the channel. If the periods are picked for each pixel, it is the index of the shortest
// period and the position in the longest period
// log_rate : the result of palette_get_average_log_rate(). All pixels have the same strengths if it is PALETTE_RATE_UNAVAILABLE
// animation : how many times the shortest period is moved by the animation
vec4 palette_get_color_at(uint channel, double log_iteration, double modular_iteration, float log_rate, double animation) {
    uint first = channel == IMC_NEXT_PALETTE ? PALETTE_LAYER_COUNT : 0;
    bool use_rate = log_rate < PALETTE_RATE_UNAVAILABLE;
    bool picked = use_rate && palette_settings.picked_by_pixel == 1 && modular_iteration >= 0
    && is_modular_matched(channel, palette_settings.coloring, palette_get_length());
    float log_cycles = use_rate ? palette_get_log_cycles(channel, log_iteration, log_rate, picked) : 0;

    uint last_layer = palette_settings.layer_count - 1;
    PalettePeriod current = PalettePeriod(last_layer, 1, palette_settings.layers[last_layer].log_period);
    uint shorter_count = 0;// of the picked periods
    double ratio;

    if (picked) {
        uint index = uint(modular_iteration);
        current = palette_get_picked(index);
        animation = palette_get_picked_animation(animation, index, current);

        while (palette_has_longer(current.layer) && palette_settings.layers[current.layer].next_multiplier <= PALETTE_PERIOD_RANGE / current.ratio) {
            current = palette_get_longer(current);
            ++shorter_count;
        }

        ratio = fract(modular_iteration) * current.ratio;
    } else {
        ratio = palette_get_ratio(channel, log_iteration, modular_iteration);
    }

    float remained = 1;// the weight of the shorter periods
    float square_sum = 0;// of the weights
    vec3 color = vec3(0);
    vec3 average = vec3(0);
    bool finished = false;

    while (!finished) {
        bool lowest = picked ? shorter_count == 0 : current.layer == 0;
        float strength = lowest ? 1 : use_rate ? palette_get_period_strength(current, log_cycles)
        : iteration_info_settings.palette_strengths[(first + current.layer) / 4][current.layer % 4];

        if (strength > 0) {
            PaletteLayer layer = palette_settings.layers[current.layer];
            double period = picked ? current.ratio : layer.period;
            double offset = fract(layer.shift) + double(layer.level_offset);
            vec4 top = palette_get_layer_color(current.layer, (ratio - animation * double(layer.animation_ratio)) / period + offset);

            float weight = remained * strength * top.a;
            // the background of the shortest period is black, and it is a part of the period
            float total = lowest ? remained : weight;

            color += weight * top.rgb;
            average += (lowest ? remained * layer.average_color.a : weight) * layer.average_color.rgb;
            square_sum += total * total;
            remained -= weight;
        }

        finished = lowest || remained <= 0;

        if (!finished) {
            current = palette_get_shorter(current);
            --shorter_count;
        }
    }

    // The contrast of the average of the unrelated colors is multiplied by sqrt(square_sum), so it is restored.
    if (square_sum < 1) {
        vec3 restored = average + (color - average) / sqrt(square_sum);
        color = clamp(restored, min(color, 0), max(color, 1));
    }

    return vec4(color, 1);
}

// modular_iteration, next_modular_iteration : see palette_get_color_at(). Single coloring method is already applied.
// log_rate : see palette_get_color_at()
vec4 palette_get_color(double log_iteration, double modular_iteration, double next_modular_iteration, float log_rate) {

    if (log_iteration == 0 || log_iteration >= iteration_info_settings.log_max_value) {
        return palette_settings.interior;
    }

    // the rank has no interval, so the speed is the same as the manual interval
    bool use_interval = is_auto_interval_used(IMC_PALETTE) && iteration_info_settings.palette_rank_points == 0;
    double speed_interval = use_interval ? iteration_info_settings.auto_intervals[IMC_PALETTE].len : double(palette_settings.interval);
    double animation = double(time_settings.time * palette_settings.animation_speed / speed_interval);

    vec4 color = palette_get_color_at(IMC_PALETTE, log_iteration, modular_iteration, log_rate, animation);
    // the colors are mixed instead of the ratios, because all colors between them would be displayed
    float next_ratio = float(iteration_info_settings.next_palette_ratio);
    if (next_ratio > 0 && is_auto_interval_used(IMC_NEXT_PALETTE)) {
        color = mix(color, palette_get_color_at(IMC_NEXT_PALETTE, log_iteration, next_modular_iteration, log_rate, animation), next_ratio);
    }

    return color;
}

vec4 palette_get_color(double log_iteration, ivec2 iter_coord) {
    float log_rate = PALETTE_RATE_UNAVAILABLE;
    if (palette_is_rate_used()) {
        float weight = palette_get_center_weight(iter_coord, ivec2(0));
        vec2 gradients[PALETTE_RATE_SAMPLES];

        for (uint i = 0; i < PALETTE_RATE_SAMPLES; ++i) {
            gradients[i] = unpack_gradient(get_modular_iteration(IMC_SLOPE, iter_coord, palette_get_rate_offset(i, weight)));
        }

        log_rate = palette_get_average_log_rate(gradients, weight);
    }

    return palette_get_color(log_iteration, get_modular_iteration(IMC_PALETTE, iter_coord), 0, log_rate);
}

#endif