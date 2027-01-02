/**
 * Keeps this page in step with the firmware.
 *
 * The browser opens its stored page at once, even while the board is off, so the
 * page can be older than the firmware. Once the board answers, a newer page is
 * downloaded in the background, and only then the page reloads.
 */
import { computed, effect, signal } from '@preact/signals';
import { useEffect } from 'preact/hooks';
import { downloadPage } from '../api/client';
import { online, outputActive, status, testPending, updateNote, updating } from './device';

const meta = (name: string) => document.querySelector<HTMLMetaElement>(`meta[name="${name}"]`)!;

/** The firmware that served this page. In `npm run dev` the markers are not filled in. */
const page = { version: '', build: '', name: '' };

/** The firmware has moved past this page. */
export const stale = computed(() => {
  const current = status.value;
  if (!current || !page.version) return false;
  // Development builds share a version; the build tells them apart.
  return current.build ? current.build !== page.build : current.version !== page.version;
});

/** Ask the user to reload, because reloading now would lose something. */
export const reloadOffered = signal(false);

// Each firmware build reloads the page by itself once; after that the button is left.
const RELOADED_FOR = 'reloadedFor';
const RELOADED = 'reloaded';

const unsaved = new Set<string>();

/** While `dirty`, the page does not reload by itself. `name` is unique per form. */
export function useUnsaved(name: string, dirty: boolean) {
  useEffect(() => {
    if (dirty) unsaved.add(name);
    else unsaved.delete(name);
  }, [name, dirty]);
}

const isEditing = () => unsaved.size > 0 || Boolean(document.activeElement?.matches('input, select'));

let downloadedFor = '';
let downloading = false;

/** Called after each answer of the board. */
export function followFirmware() {
  const current = status.value;
  if (!current || !page.version) return;
  if (!stale.value) reloadOffered.value = false;

  const build = current.build ?? current.version;
  const wanted = `${build} ${current.name}`;
  const outputBusy = testPending.value || outputActive.value || Boolean(current.tests?.pending);
  // A new board name also changes the page, but needs no reload.
  const outdated = stale.value || Boolean(current.name && current.name !== page.name);
  // The board answers one request at a time: keep it free for a Stop command.
  if (outdated && downloadedFor !== wanted && !outputBusy && !updating.value) {
    if (!downloading) download(wanted);
    return;
  }
  if (stale.value) reloadOnce(build, outputBusy || updating.value || isEditing());
}

async function download(wanted: string) {
  downloading = true;
  try {
    await downloadPage();
    downloadedFor = wanted;
  } catch {
    reloadOffered.value = stale.value; // The next answer tries again.
  }
  downloading = false;
  if (downloadedFor === wanted && online.value) followFirmware();
}

function reloadOnce(build: string, busy: boolean) {
  if (busy || !firstReloadFor(build)) reloadOffered.value = true;
  else location.reload();
}

/** Without storage a reload loop could not be noticed, so the answer is no. */
function firstReloadFor(build: string) {
  try {
    if (sessionStorage.getItem(RELOADED_FOR) === build) return false;
    sessionStorage.setItem(RELOADED_FOR, build);
    sessionStorage.setItem(RELOADED, '1');
    return true;
  } catch {
    return false;
  }
}

export function startPageUpdates() {
  const version = meta('firmware-version').content;
  if (!version.startsWith('__')) {
    page.version = version;
    page.build = meta('firmware-build').content;
    page.name = meta('apple-mobile-web-app-title').content;
  }
  // "Add to Home Screen" takes the name from the page.
  effect(() => {
    const name = status.value?.name;
    if (!name) return;
    document.title = `${name} · Máy cà phê`;
    meta('apple-mobile-web-app-title').content = name;
  });
  // Keep the outcome of an update visible across the automatic reload.
  try {
    if (sessionStorage.getItem(RELOADED)) updateNote.value = { text: `Đã tải lại trang theo bản ${page.version}.` };
    sessionStorage.removeItem(RELOADED);
  } catch { /* Storage is blocked: nothing to show. */ }
}
