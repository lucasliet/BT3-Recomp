/*
 * Heap budget for the PS5 title. ps5-opengl's app_heap.c reserves 128 MiB unless the title defines
 * ps5_opengl_heap_size; the runtime (32 MiB of guest RAM, GS memory, the texture cache and the GL
 * driver's CPU side) needs more. A larger size is taken from direct memory, and app_heap.c falls back
 * to smaller sizes when that fails. 1.5 GiB is BattleShip-Remix's figure, a starting point to measure.
 * Adapted from BattleShip-Remix port/ps5/ps5_heap_size.c (MIT).
 */
#ifdef __PS5__

#include <stddef.h>

const size_t ps5_opengl_heap_size = 1536u * 1024u * 1024u;

#endif
