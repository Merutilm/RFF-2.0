//
// Modified by Claude Opus 5.6 on 2026-12-26.
//
#ifndef ENUMS_INCLUDE
#define ENUMS_INCLUDE

// Iteration Coloring Method
#define ICM_LINEAR 0
#define ICM_SQUARE_ROOT 1
#define ICM_LOG 2

// Single Iteration Coloring Method
#define SICM_NONE 0
#define SICM_NORMAL 1
#define SICM_REVERSED 2

// Stripe Type
#define ST_NONE 0
#define ST_SINGLE_DIRECTION 1
#define ST_SMOOTH 2
#define ST_SMOOTH_SQUARED 3
#define ST_TRIANGLE 4
#define ST_PULSE 5
#define ST_DOUBLE 6
#define ST_CONTOUR 7

// Iteration Modular Channel
#define IMC_PALETTE 0
#define IMC_STRIPE1 1
#define IMC_STRIPE2 2
#define IMC_SLOPE 3
#define IMC_COUNT 4
// only the video has this channel
#define IMC_NEXT_PALETTE 4
#define IMC_VIDEO_COUNT 5

// Perturbation Main Iterator
#define PMI_CPU 0
#define PMI_GPU 1

// HNRE Status
#define HS_NOT_STARTED 0
#define HS_RUNNING 1
#define HS_ESCAPED 2
#define HS_MAX_REACHED 3
#define HS_REAL_AXIS 4

// Compute Shader Pixel Result
#define CSPR_RUNNING 0
#define CSPR_COMPLETED 1
#define CSPR_INTERPOLATED 2
// The interior of the real axis, finished without iterations. The pixels next to it are not interpolated.
#define CSPR_REAL_AXIS 3

#endif