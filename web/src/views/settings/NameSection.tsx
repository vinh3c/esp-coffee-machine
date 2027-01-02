import type { TargetedSubmitEvent } from 'preact';
import { useEffect, useState } from 'preact/hooks';
import { rename } from '../../api/client';
import { BoardError, describeError } from '../../api/errors';
import { Link } from '../../components/Link';
import { MessageLine, type Message } from '../../components/MessageLine';
import { TextField } from '../../components/TextField';
import { localAddress } from '../../lib/format';
import { patchStatus, status } from '../../stores/device';
import { useUnsaved } from '../../stores/pageUpdate';

const VALID_NAME = /^[a-z0-9]([a-z0-9-]{0,25}[a-z0-9])?$/;

export function NameSection() {
  const saved = status.value?.name ?? '';
  const ip = status.value?.wifi.ip;
  const [name, setName] = useState('');
  const [saving, setSaving] = useState(false);
  const [result, setResult] = useState<Message | null>(null);

  // Refill the field only when the stored name changes, not while it is edited.
  useEffect(() => setName(saved), [saved]);
  useUnsaved('name', name !== saved || saving);

  async function save(event: TargetedSubmitEvent<HTMLFormElement>) {
    event.preventDefault();
    setSaving(true);
    setResult({ text: 'Đang kiểm tra trong mạng…' });
    try {
      if (!VALID_NAME.test(name)) throw new BoardError('invalid_name');
      await rename(name);
      patchStatus(() => ({ name, hostname: name, name_peer: '' }));
      setResult({
        text: (
          <>
            Đã đổi tên. Địa chỉ mới: <Link url={localAddress(name)} />
            {ip && <> · IP vẫn dùng được: <Link url={`http://${ip}/`} /></>}
          </>
        ),
      });
    } catch (error) {
      const taken = error instanceof BoardError && error.code === 'name_taken';
      setResult({
        text: taken ? `Tên “${name}” đang được thiết bị ở ${error.answer.ip} dùng. Chưa đổi tên.` : describeError(error),
        bad: true,
      });
    }
    setSaving(false);
  }

  return (
    <section>
      <h2>Tên thiết bị</h2>
      <form id="n-form" onSubmit={save}>
        <TextField
          id="n-name"
          label="Tên trong mạng (mở máy bằng tên.local)"
          value={name}
          onChange={setName}
          maxLength={27}
          required
          help="Chữ thường không dấu, số và dấu gạch ngang; không bắt đầu hay kết thúc bằng gạch ngang; tối đa 27 ký tự."
        />
        <button id="n-save" className="main" disabled={saving}>Lưu tên</button>
        <MessageLine id="n-result" message={result} />
      </form>
    </section>
  );
}

/** Two boards with one name: says which address still opens this one. */
export function NameConflict() {
  const { name = '', hostname = '', name_peer: peer = '', wifi } = status.value ?? {};
  // mDNS gave this board a suffix, because another device had the name first.
  const renamed = hostname !== name;
  const conflict = Boolean(name) && (renamed || Boolean(peer));
  const byIp = wifi?.ip && <Link url={`http://${wifi.ip}/`} />;
  return (
    <section id="name-conflict" className="bad wide" role="alert" hidden={!conflict}>
      {conflict && (
        <>
          Trùng tên “{name}”: {peer ? `máy ở ${peer}` : 'một thiết bị khác trong mạng'} cũng đang dùng.{' '}
          {renamed
            ? <>Máy này đang trả lời ở <Link url={localAddress(hostname)} />{byIp && <> hoặc {byIp}</>}</>
            : <>{name}.local có thể mở nhầm máy{byIp && <>; máy này ở {byIp}</>}</>}
          . Đổi tên một máy trong Settings.
        </>
      )}
    </section>
  );
}
