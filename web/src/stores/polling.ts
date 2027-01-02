/**
 * Brings the board's status into the stores, by asking every two seconds.
 * Views never see where a status comes from: when the board can push live values,
 * for example over SSE, only this file changes.
 */
import { checkForUpdateQuietly, getStatus } from '../api/client';
import type { Status } from '../api/types';
import { occupied, online, restartingFrom, status, updateNote, uploadProgress } from './device';
import { hasTab, openTab, tab } from './navigation';
import { followFirmware } from './pageUpdate';
import { recordSample } from './telemetry';

let timer = 0;
let asking = false;
let askAgain = false;
let updateChecked = false;

export async function refresh() {
  if (asking) {
    askAgain = true;
    return;
  }
  asking = true;
  clearTimeout(timer);
  // The board answers one request at a time, and an upload is one long request.
  if (uploadProgress.value === null) {
    try {
      receive(await getStatus());
      await checkForUpdateOnce();
    } catch {
      online.value = false;
      recordSample(null);
    }
  }
  asking = false;
  const delay = askAgain ? 0 : status.value?.update.state === 'installing' ? 1000 : 2000;
  askAgain = false;
  timer = window.setTimeout(refresh, delay);
}

function receive(next: Status) {
  const first = status.value === null;
  status.value = next;
  online.value = true;
  recordSample(next.telemetry);
  followRestart(next);
  if (first && !hasTab() && (next.setup || next.wifi.state === 'unconfigured')) openTab('settings');
  followFirmware();
}

function followRestart({ version, update }: Status) {
  if (update.state === 'restarting') {
    restartingFrom.value = version;
    updateNote.value = null;
  } else if (restartingFrom.value !== null) {
    updateNote.value = {
      text: version === restartingFrom.value
        ? `Máy đã khởi động lại, đang chạy ${version}.`
        : `Đã cập nhật lên ${version}.`,
    };
    restartingFrom.value = null;
  } else if (update.state === 'installing') {
    updateNote.value = null;
  }
}

/** Once per visit, and never during Function Tests. */
async function checkForUpdateOnce() {
  const { wifi, update } = status.value!;
  if (updateChecked || wifi.state !== 'connected' || update.state !== 'idle' || occupied.value || tab.value === 'tests') return;
  updateChecked = true;
  await checkForUpdateQuietly();
}

export function startPolling() {
  // iOS suspends the app in the background: ask at once when it returns.
  document.addEventListener('visibilitychange', () => { if (!document.hidden) refresh(); });
  window.addEventListener('pageshow', refresh);
  window.addEventListener('focus', refresh);
  refresh();
}
