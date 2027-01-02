import type { TargetedSubmitEvent } from 'preact';
import { useState } from 'preact/hooks';
import { setPassword } from '../../api/client';
import { describeError } from '../../api/errors';
import { MessageLine, type Message } from '../../components/MessageLine';
import { TextField } from '../../components/TextField';
import { status } from '../../stores/device';
import { useUnsaved } from '../../stores/pageUpdate';

/** From the home network only; during setup the Wi-Fi form has this field. */
export function PasswordSection() {
  const [value, setValue] = useState('');
  const [result, setResult] = useState<Message | null>(null);
  useUnsaved('web password', value !== '');

  async function save(event: TargetedSubmitEvent<HTMLFormElement>) {
    event.preventDefault();
    if (!value && !confirm('Bỏ mật khẩu? Ai trong mạng nhà cũng cập nhật được máy.')) return;
    try {
      await setPassword(value);
      setValue('');
      setResult({ text: value ? 'Đã lưu mật khẩu mới.' : 'Đã bỏ mật khẩu.' });
    } catch (error) { setResult({ text: describeError(error), bad: true }); }
  }

  return (
    <section id="p-section" hidden={!status.value || status.value.setup}>
      <details>
        <summary>Mật khẩu trang web: <span id="p-text">{status.value?.password_required ? 'đang bật' : 'không dùng'}</span></summary>
        <form id="p-form" onSubmit={save}>
          <TextField
            id="p-new"
            label="Mật khẩu mới"
            value={value}
            onChange={setValue}
            maxLength={32}
            help="Từ 8 ký tự, không dấu, không khoảng trắng. Để trống: ai trong mạng nhà cũng cập nhật được máy. Nếu quên, giữ nút BOOT 5 giây để về mật khẩu gốc; Wi-Fi đã lưu cũng bị xóa."
          />
          <button className="main">Lưu mật khẩu</button>
          <MessageLine id="p-result" message={result} />
        </form>
      </details>
    </section>
  );
}
