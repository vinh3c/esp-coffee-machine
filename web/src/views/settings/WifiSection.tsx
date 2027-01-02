import type { TargetedSubmitEvent } from 'preact';
import { useEffect, useRef, useState } from 'preact/hooks';
import { connectWifi, getNetworks, setPassword } from '../../api/client';
import { describeCode, describeError } from '../../api/errors';
import type { Network, Wifi } from '../../api/types';
import { TextField } from '../../components/TextField';
import { patchStatus, status } from '../../stores/device';
import { useUnsaved } from '../../stores/pageUpdate';

export function WifiSection() {
  const wifi = status.value?.wifi;
  const setup = status.value?.setup ?? false;
  const savedPassword = status.value?.password ?? '';
  const connecting = wifi?.state === 'connecting';
  const needsWifi = wifi !== undefined && wifi.state !== 'connected';

  const [open, setOpen] = useState(false);
  const [networks, setNetworks] = useState<Network[] | null>(null);
  const [scanning, setScanning] = useState(false);
  const [failure, setFailure] = useState('');
  const [ssid, setSsid] = useState('');
  const [wifiPassword, setWifiPassword] = useState('');
  const [webPassword, setWebPassword] = useState('');
  const passwordField = useRef<HTMLInputElement>(null);
  const opened = useRef(false);

  // Without Wi-Fi this form is why the user is here: open it, once.
  useEffect(() => {
    if (!needsWifi || opened.current) return;
    opened.current = true;
    setOpen(true);
    if (setup) scan();
  }, [needsWifi]);

  // During setup the board suggests the web password printed in its log.
  useEffect(() => setWebPassword(savedPassword), [savedPassword]);
  useUnsaved('wifi', Boolean(ssid || wifiPassword) || (setup && webPassword !== savedPassword));

  async function scan() {
    setScanning(true);
    try {
      setNetworks(await getNetworks());
      setFailure('');
    } catch (error) { setFailure(describeError(error)); }
    setScanning(false);
  }

  function pick(name: string) {
    if (!name) return;
    setSsid(name);
    passwordField.current?.focus();
  }

  async function connect(event: TargetedSubmitEvent<HTMLFormElement>) {
    event.preventDefault();
    setFailure('');
    try {
      if (setup && webPassword !== savedPassword) {
        await setPassword(webPassword);
        patchStatus(() => ({ password: webPassword }));
      }
      await connectWifi(ssid, wifiPassword);
      patchStatus(current => ({ wifi: { ...current.wifi, state: 'connecting', ssid, error: '' } }));
    } catch (error) { setFailure(describeError(error)); }
  }

  const problem = failure || (wifi?.error ? describeCode(wifi.error) : '');
  return (
    <section>
      <details id="wifi" open={open} onToggle={event => setOpen(event.currentTarget.open)}>
        <summary>Wi-Fi: <span id="w-text">{describeWifi(wifi)}</span></summary>
        <p id="w-error" className="bad" role="alert" hidden={!problem}>{problem}</p>
        <form id="w-form" onSubmit={connect}>
          <TextField id="ssid" label="Tên mạng (2.4 GHz)" value={ssid} onChange={setSsid} maxLength={32} required />
          {networks && <NetworkPicker networks={networks} onPick={pick} />}
          <button type="button" id="scan" disabled={scanning || connecting} onClick={scan}>
            {scanning ? 'Đang tìm…' : 'Tìm mạng'}
          </button>
          <TextField
            id="wpass"
            type="password"
            label="Mật khẩu Wi-Fi"
            value={wifiPassword}
            onChange={setWifiPassword}
            maxLength={64}
            inputRef={passwordField}
          />
          {setup && (
            <TextField
              id="newpass"
              label="Mật khẩu trang web (không bắt buộc)"
              value={webPassword}
              onChange={setWebPassword}
              maxLength={32}
              help="Dùng khi cập nhật hoặc đổi cài đặt từ Wi-Fi nhà. Từ 8 ký tự, không dấu, không khoảng trắng. Để trống: ai trong mạng nhà cũng cập nhật được máy."
            />
          )}
          <button id="connect" className="main" disabled={connecting}>Kết nối</button>
        </form>
      </details>
    </section>
  );
}

function describeWifi(wifi?: Wifi) {
  switch (wifi?.state) {
    case 'connected': return wifi.ssid;
    case 'connecting': return `đang kết nối ${wifi.ssid}…`;
    case 'disconnected': return `mất kết nối ${wifi.ssid}`;
    case 'unconfigured': return 'chưa cài đặt';
    default: return '…';
  }
}

function NetworkPicker({ networks, onPick }: { networks: Network[]; onPick: (name: string) => void }) {
  return (
    <select
      id="pick"
      aria-label="Chọn mạng tìm thấy"
      style={{ marginTop: '8px' }}
      onChange={event => onPick(event.currentTarget.value)}
    >
      <option value="">{networks.length ? 'Chọn mạng tìm thấy…' : 'Không thấy mạng nào'}</option>
      {networks.map(({ ssid, secured }) => (
        <option key={ssid} value={ssid}>{secured ? ssid : `${ssid} (không mật khẩu)`}</option>
      ))}
    </select>
  );
}
