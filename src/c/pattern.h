#pragma once

/*
 * Vibration patterns of the alarm. Standard C headers only, no <pebble.h>:
 * tests/c/ compiles pattern.c with the host compiler.
 */
#include <stddef.h>
#include <stdint.h>

/**
 * Most segments in one pattern: the firmware plays at most 256 steps of a
 * custom vibe pattern.
 */
#define PATTERN_MAX_SEGMENTS 256

/**
 * Longest single segment: the firmware caps each step at 10 s.
 */
#define PATTERN_MAX_SEGMENT_MS 10000

/**
 * One vibration pattern: alternating on/off durations in ms, starting with on.
 */
typedef struct {
  const char *name;
  const uint32_t *segments;
  size_t count;
} Pattern;

/**
 * One round of a pattern, in the shape of the SDK's VibePattern: the steps
 * that one vibes_enqueue_custom_pattern() call plays. Every table starts and
 * ends with a vibration step, so no pause trails a round; the alarm adds its
 * pause between rounds with a timer, the preview plays one round only.
 */
typedef struct {
  /** On/off durations in ms, starting with on. */
  const uint32_t *durations;
  /** Number of durations, at most PATTERN_MAX_SEGMENTS. */
  uint32_t num_segments;
  /** Run time of the round in ms. */
  uint32_t ms;
} PatternRound;

/**
 * Returns the number of patterns in the table.
 *
 * @return The count; pattern ids run from 0 to the count - 1.
 */
size_t pattern_count(void);

/**
 * Finds a pattern by the PATTERN id that the phone sends.
 *
 * @param id The pattern id (0 is Reveille).
 * @return The pattern; Reveille when id is out of range.
 */
const Pattern *pattern_get(int32_t id);

/**
 * Adds up the on and off durations of one round of a pattern.
 *
 * @param pattern The pattern.
 * @return The length of one round in ms, without the pause after it.
 */
uint32_t pattern_ms(const Pattern *pattern);

/**
 * Returns one round of a pattern: what the alarm plays before each pause,
 * and what the vibration preview plays once.
 *
 * @param id The pattern id (0 is Reveille).
 * @return The round; Reveille's when id is out of range.
 */
PatternRound pattern_round(int32_t id);
