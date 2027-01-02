import type { Status } from '../api/types';
import { online, status } from '../stores/device';

/**
 * This view gets shared in screenshots: no network, address or version here.
 * Notices stay generic and link to Settings for the details.
 */
export function Dashboard({ hidden }: { hidden: boolean }) {
  return (
    <div id="page-dashboard" className="grid" aria-label="Dashboard" hidden={hidden}>
      <Notices />
      <section className="wide hero">
        <h2>Shot đang pha</h2>
        <Reading unit="giây" />
        <p>Chưa có dữ liệu shot</p>
        <p className="muted">Thời gian và tiến trình pha sẽ hiển thị tại đây khi tích hợp điều khiển pha.</p>
      </section>
      <div className="metrics wide">
        <section className="hero">
          <h2>Nhiệt độ</h2>
          <Reading unit="°C" />
          <p className="muted">Chưa tích hợp cảm biến</p>
        </section>
        <section className="hero">
          <h2>Áp suất</h2>
          <Reading unit="bar" />
          <p className="muted">Chưa tích hợp cảm biến</p>
        </section>
      </div>
      <MachineLog />
      <section className="wide">
        <h2>Gia nhiệt nồi hơi</h2>
        <p>Chưa có điều khiển nhiệt độ tự động. Phép thử tín hiệu SSR nằm trong Function Tests.</p>
      </section>
    </div>
  );
}

/** No sensor is connected yet. */
const Reading = ({ unit }: { unit: string }) => <p className="reading">— <span className="unit">{unit}</span></p>;

function Notices() {
  const notices = online.value && status.value ? findNotices(status.value) : [];
  return (
    <div id="notices" className="wide" role="status" hidden={notices.length === 0}>
      {notices.map(({ text, bad }) => (
        <p key={text} className={bad ? 'bad' : ''}>{text} <a href="#settings">Xem trong Settings</a></p>
      ))}
    </div>
  );
}

function findNotices({ name, hostname, name_peer, update }: Status) {
  const notices: { text: string; bad?: boolean }[] = [];
  if (name && (hostname !== name || name_peer)) notices.push({ text: 'Máy có cảnh báo thiết bị.', bad: true });
  if (update.state === 'available') notices.push({ text: 'Có bản cập nhật mới.' });
  if (update.state === 'installing' || update.state === 'restarting') notices.push({ text: 'Máy đang cập nhật.' });
  return notices;
}

/** The coffee machine only; board and network state are in Settings. */
function MachineLog() {
  const tests = online.value ? status.value?.tests : undefined;
  const output = (active?: boolean) => {
    if (tests?.supported === false) return <Tag kind="note" text="KHÔNG CÓ" />;
    if (active === undefined) return <Tag kind="note" text="KHÔNG RÕ" />;
    return active ? <Tag kind="warn" text="BẬT" /> : <Tag text="TẮT" />;
  };
  return (
    <ul id="log" className="log wide" aria-label="Trạng thái máy">
      {online.value !== null && (
        <>
          <li><span>Kết nối với máy</span> {online.value ? <Tag text="OK" /> : <Tag kind="bad" text="MẤT" />}</li>
          <li><span>Cảm biến nhiệt độ</span> <Tag kind="note" text="CHƯA CÓ" /></li>
          <li><span>Cảm biến áp suất</span> <Tag kind="note" text="CHƯA CÓ" /></li>
          <li><span>Dữ liệu shot</span> <Tag kind="note" text="CHƯA CÓ" /></li>
          <li><span>Lệnh van</span> {output(tests?.valve_active)}</li>
          <li><span>Lệnh gia nhiệt</span> {output(tests?.heater_active)}</li>
        </>
      )}
    </ul>
  );
}

const Tag = ({ text, kind }: { text: string; kind?: 'note' | 'warn' | 'bad' }) => <b className={kind}>{text}</b>;
