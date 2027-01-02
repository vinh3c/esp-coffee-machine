import { useRef, useState } from 'preact/hooks';
import { checkForUpdate, installUpdate, uploadFirmware } from '../../api/client';
import { BoardError, describeCode, describeError } from '../../api/errors';
import { askPassword, getPassword } from '../../api/password';
import type { Update } from '../../api/types';
import { Row } from '../../components/Row';
import type { Message } from '../../components/MessageLine';
import { occupied, patchStatus, restartingFrom, status, updateNote, uploadProgress } from '../../stores/device';
import { useUnsaved } from '../../stores/pageUpdate';

const showError = (error: unknown) => { updateNote.value = { text: describeError(error), bad: true }; };
const setUpdateState = (state: Update['state']) =>
  patchStatus(({ update }) => ({ update: { ...update, state } }));

export function FirmwareSection() {
  const update = status.value?.update;
  const uploading = uploadProgress.value !== null;
  const message = currentMessage(update);

  async function check() {
    updateNote.value = null;
    try {
      await checkForUpdate();
      setUpdateState('checking');
    } catch (error) { showError(error); }
  }

  async function install(version: string) {
    if (!confirm(`Cập nhật lên ${version}? Máy sẽ khởi động lại. Đừng cập nhật khi đang pha.`)) return;
    updateNote.value = null;
    try {
      await installUpdate(version);
      setUpdateState('installing');
    } catch (error) { showError(error); }
  }

  return (
    <section>
      <h2>Firmware</h2>
      <Row label="Đang chạy" id="version">{status.value?.version ?? '…'}</Row>
      <Row label="Bản mới nhất" id="latest">{update?.latest || 'Chưa kiểm tra'}</Row>
      <p id="rolled" className="bad" hidden={!update?.rolled_back}>
        Bản {update?.rolled_back} không chạy ổn định nên máy đã quay về bản cũ.
      </p>
      <p id="u-text" role="status" className={message.bad ? 'bad' : ''}>{message.text}</p>
      <progress
        id="bar"
        max={100}
        value={uploadProgress.value ?? update?.progress ?? 0}
        aria-label="Tiến độ cập nhật"
        hidden={!uploading && update?.state !== 'installing'}
      />
      {update?.state === 'available' && !uploading && (
        <button id="install" className="main" disabled={occupied.value} onClick={() => install(update.latest)}>
          Cập nhật lên {update.latest}
        </button>
      )}
      <button id="check" disabled={occupied.value || status.value?.wifi.state !== 'connected'} onClick={check}>
        Kiểm tra bản mới
      </button>
      <UploadForm />
    </section>
  );
}

function currentMessage(update?: Update): Message {
  if (uploadProgress.value !== null) return { text: `Đang tải lên… ${uploadProgress.value}%. Đừng tắt máy.` };
  if (updateNote.value) return updateNote.value;
  switch (update?.state) {
    case 'checking': return { text: 'Đang kiểm tra…' };
    case 'current': return { text: 'Bạn đang dùng bản mới nhất.' };
    case 'available': return { text: 'Có bản mới.' };
    case 'installing': return { text: `Đang cài… ${update.progress}%. Đừng tắt máy.` };
    case 'restarting': return { text: 'Cài xong. Máy đang khởi động lại…' };
    case 'failed': return { text: describeCode(update.error), bad: true };
    default: return { text: '' };
  }
}

/** Installs a local .bin file, without the Internet. */
function UploadForm() {
  const input = useRef<HTMLInputElement>(null);
  const [file, setFile] = useState<File | null>(null);
  useUnsaved('firmware file', file !== null);

  async function upload() {
    if (!file) return showError(new BoardError('invalid_image'));
    if (!confirm(`Cài ${file.name}? Máy sẽ khởi động lại. Đừng cập nhật khi đang pha.`)) return;
    // Ask before the upload rather than after it. The setup network needs no password.
    const needsPassword = !status.value?.setup && status.value?.password_required !== false;
    if (needsPassword && !getPassword() && !askPassword('Nhập mật khẩu trang web')) return;
    updateNote.value = null;
    uploadProgress.value = 0;
    try {
      await uploadFirmware(file, percent => { uploadProgress.value = percent; });
      input.current!.value = '';
      setFile(null);
      restartingFrom.value = status.value?.version ?? '';
      updateNote.value = { text: 'Cài xong. Máy đang khởi động lại…' };
    } catch (error) { showError(error); }
    uploadProgress.value = null;
  }

  return (
    <details style={{ marginTop: '14px' }}>
      <summary>Cập nhật từ file .bin</summary>
      <label id="file-label" for="file">File firmware ({status.value?.target}.bin)</label>
      <input
        id="file"
        ref={input}
        type="file"
        accept=".bin"
        onChange={event => setFile(event.currentTarget.files?.[0] ?? null)}
      />
      <button id="upload" disabled={occupied.value} onClick={upload}>Tải lên và cài</button>
    </details>
  );
}
