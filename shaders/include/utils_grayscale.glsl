//
// Created by Claude Opus 5.6 on 2026-12-26.
//
#ifndef UTILS_GRAYSCALE_INCLUDE
#define UTILS_GRAYSCALE_INCLUDE

float grayscale(vec3 color) {
    return color.r * 0.3 + color.g * 0.59 + color.b * 0.11;
}

// saturation : 0 if the color is not changed, -1 if it is gray
vec3 saturate_color(vec3 color, float saturation) {
    float gray = grayscale(color);
    return color + (color - vec3(gray, gray, gray)) * saturation;
}

#endif
