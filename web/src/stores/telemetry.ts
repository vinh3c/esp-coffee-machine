/** Load of the board over the last minute. */
import { computed, signal } from '@preact/signals';
import type { Telemetry } from '../api/types';
import { status } from './device';

export const WINDOW_MS = 60000;

// Orange marks high load only; red stays reserved for faults.
export const HIGH_CPU = 70;
export const HIGH_MEMORY = 80;
export const HIGH_FLASH = 90;

/** Percentages; null where the board gave no usable value. */
export interface Sample {
  time: number;
  core0: number | null;
  core1: number | null;
  heap: number | null;
}

/** Oldest first. */
export const samples = signal<Sample[]>([]);

/** The latest values, or null while disconnected. */
export const telemetry = signal<Telemetry | null>(null);

/** Stays known while disconnected, so that the chart keeps its layout. */
export const hasTwoCores = computed(() => {
  const layout = telemetry.value ?? status.value?.telemetry;
  return layout?.cpu_count === undefined ? layout?.core1_load_percent !== undefined : layout.cpu_count === 2;
});

/** Null unless the result is a real percentage. */
export function percentOf(part: number | null | undefined, whole: number | undefined) {
  const percent = (100 * (part ?? NaN)) / (whole ?? NaN);
  return percent >= 0 && percent <= 100 ? percent : null;
}

/** Null marks a moment without an answer: the charts leave a gap. */
export function recordSample(next: Telemetry | null) {
  telemetry.value = next;
  const time = performance.now();
  const sample: Sample = {
    time,
    core0: percentOf(next?.core0_load_percent, 100),
    core1: percentOf(next?.core1_load_percent, 100),
    heap: percentOf(next?.heap_used_bytes, next?.heap_total_bytes),
  };
  samples.value = [...samples.value, sample].filter(({ time: past }) => past >= time - WINDOW_MS).slice(-64);
}
