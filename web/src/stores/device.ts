/** What the page knows about the board. Views read it; polling.ts keeps it current. */
import { computed, signal } from '@preact/signals';
import type { Status } from '../api/types';
import type { Message } from '../components/MessageLine';

/** The last answer of the board. Kept while disconnected, so check `online` before trusting it. */
export const status = signal<Status | null>(null);

/** Null until the first request ends. */
export const online = signal<boolean | null>(null);

/** Percent of a firmware file already sent, or null when none is being sent. */
export const uploadProgress = signal<number | null>(null);

/** The version that was running when the board began to restart after an update. */
export const restartingFrom = signal<string | null>(null);

/** Outcome of an update; shown instead of the update state. */
export const updateNote = signal<Message | null>(null);

/** A test command is on its way. */
export const testPending = signal(false);

export const outputActive = computed(() =>
  Boolean(status.value?.tests?.valve_active || status.value?.tests?.heater_active));

export const updating = computed(() =>
  uploadProgress.value !== null || ['installing', 'restarting'].includes(status.value?.update.state ?? ''));

/** No new check, update or test may start. */
export const occupied = computed(() =>
  updating.value || status.value?.update.state === 'checking' || outputActive.value || testPending.value);

/** Shows the effect of a command at once, before the next answer confirms it. */
export function patchStatus(change: (current: Status) => Partial<Status>) {
  if (status.value) status.value = { ...status.value, ...change(status.value) };
}
