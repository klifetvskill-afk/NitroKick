// Minimaler Ersatz fuer libctru, damit audio.c am PC laeuft (Klangtest)
#pragma once
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
typedef int16_t s16; typedef uint8_t u8; typedef uint32_t u32; typedef int32_t Result;
#define R_FAILED(r) ((r) < 0)
static inline void* linearAlloc(size_t n) { return malloc(n); }
static inline void linearFree(void* p) { free(p); }
static inline void DSP_FlushDataCache(const void* p, u32 n) { (void)p; (void)n; }
typedef struct { void* data_vaddr; u32 nsamples; bool looping; int status; } ndspWaveBuf;
enum { NDSP_OUTPUT_STEREO, NDSP_INTERP_LINEAR, NDSP_FORMAT_MONO_PCM16, NDSP_WBUF_FREE };
static inline Result ndspInit(void) { return 0; }
static inline void ndspExit(void) {}
static inline void ndspSetOutputMode(int m) { (void)m; }
static inline void ndspChnReset(int c) { (void)c; }
static inline void ndspChnSetInterp(int c, int i) { (void)c; (void)i; }
static inline void ndspChnSetRate(int c, float r) { (void)c; (void)r; }
static inline void ndspChnSetFormat(int c, int f) { (void)c; (void)f; }
static inline void ndspChnWaveBufClear(int c) { (void)c; }
static inline void ndspChnSetMix(int c, float* m) { (void)c; (void)m; }
static inline void ndspChnWaveBufAdd(int c, ndspWaveBuf* w) { (void)c; (void)w; }
static inline bool ndspChnIsPlaying(int c) { (void)c; return false; }
static inline void svcSleepThread(long long ns) { (void)ns; }
