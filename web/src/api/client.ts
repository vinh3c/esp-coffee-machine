/** Every request to the board is in this file. */
import { BoardError } from './errors';
import { askPassword, getPassword, rememberPassword } from './password';
import type { Network, Output, Status } from './types';

const timeout = (ms: number) => AbortSignal.timeout?.(ms);

/** Commands need the password; the board also refuses them without this header. */
async function command<Answer = unknown>(path: string, body?: object, limit?: number): Promise<Answer> {
  for (;;) {
    const response = await fetch(path, {
      method: body ? 'POST' : 'GET',
      headers: { 'X-Device-Password': getPassword(), ...(body && { 'Content-Type': 'application/json' }) },
      body: body && JSON.stringify(body),
      signal: limit ? timeout(limit) : undefined,
    });
    const answer = await response.json();
    if (response.status === 401) {
      if (askPassword(getPassword() ? 'Mật khẩu trang web chưa đúng, nhập lại' : 'Nhập mật khẩu trang web')) continue;
      throw new BoardError('password');
    }
    if (!response.ok) throw new BoardError(answer.error, answer);
    if (getPassword()) rememberPassword(getPassword());
    return answer;
  }
}

export async function getStatus(): Promise<Status> {
  const response = await fetch('/api/status', { cache: 'no-store', signal: timeout(5000) });
  if (!response.ok) throw new Error('status');
  return response.json();
}

export const getNetworks = () => command<Network[]>('/api/networks');
export const connectWifi = (ssid: string, password: string) => command('/api/wifi', { ssid, password });
export const rename = (name: string) => command('/api/name', { name }, 8000);
export const switchOutput = (output: Output, action: 'start' | 'stop') =>
  command(`/api/tests/${output}`, { action }, 5000);

export async function setPassword(password: string) {
  await command('/api/password', { password });
  rememberPassword(password);
}

export const checkForUpdate = () => command('/api/update/check', {});
export const installUpdate = (version: string) => command('/api/update/install', { version });

/** The same check without the password, so that it never asks for one by itself. */
export const checkForUpdateQuietly = () =>
  fetch('/api/update/check', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: '{}' });

/** Ends once the board has the whole image. fetch() cannot report upload progress. */
export function uploadFirmware(file: File, onProgress: (percent: number) => void) {
  return new Promise<void>((resolve, reject) => {
    const request = new XMLHttpRequest();
    request.open('POST', '/api/firmware');
    request.setRequestHeader('X-Device-Password', getPassword());
    request.upload.onprogress = event => onProgress(Math.round((100 * event.loaded) / event.total));
    request.onloadend = () => {
      if (request.status === 202) {
        if (getPassword()) rememberPassword(getPassword());
        resolve();
        return;
      }
      if (request.status === 401) rememberPassword('');
      let code = 'upload_failed';
      try { code = JSON.parse(request.responseText).error ?? code; } catch { /* No answer at all. */ }
      reject(new BoardError(code));
    };
    request.send(file);
  });
}

/** Replaces the browser's stored page, so that a reload shows the newer one at once. */
export async function downloadPage() {
  const response = await fetch('/', { cache: 'reload', signal: timeout(15000) });
  if (!response.ok) throw new Error('page');
  await response.text();
}
