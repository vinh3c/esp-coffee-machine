import type { ComponentChildren } from 'preact';
import { useState } from 'preact/hooks';
import { getStatus, switchOutput } from '../api/client';
import { describeError, isUnreachable } from '../api/errors';
import type { Output } from '../api/types';
import { MessageLine, type Message } from '../components/MessageLine';
import { occupied, online, patchStatus, status, testPending } from '../stores/device';
import { followFirmware, stale } from '../stores/pageUpdate';

/** The firmware ends every test by itself after two seconds, whatever this page does. */
export function FunctionTests({ hidden }: { hidden: boolean }) {
  const [result, setResult] = useState<Message | null>(null);

  async function run(output: Output, action: 'start' | 'stop') {
    testPending.value = true;
    setResult(null);
    try {
      if (action === 'start') {
        // Never switch an output on from a page the firmware has moved past.
        status.value = await getStatus();
        if (stale.value) return;
      }
      await switchOutput(output, action);
      patchStatus(({ tests }) => ({ tests: { ...tests, [`${output}_active`]: action === 'start' } }));
      setResult({
        text: action === 'start'
          ? 'Đã gửi lệnh ON. Máy tự tắt sau 2 giây, kể cả khi đóng trang hoặc mất Wi-Fi.'
          : 'Đã gửi lệnh OFF.',
      });
    } catch (error) {
      if (isUnreachable(error)) online.value = false;
      setResult({ text: describeError(error), bad: true });
    } finally {
      testPending.value = false;
      followFirmware();
    }
  }

  return (
    <div id="page-tests" className="grid" aria-label="Function Tests" hidden={hidden}>
      <OutputTest
        output="valve"
        title="Kiểm tra van xả áp"
        intro="Thử riêng van khi đấu dây và setup. Mỗi lần thử cấp lệnh ON trong 2 giây rồi tự trở về OFF."
        startLabel="Thử van 2 giây"
        onRun={run}
      >
        <p className="muted">
          GPIO4 · SSR kích mức thấp. Trạng thái bên trên là lệnh điện, chưa có phản hồi vị trí van. Chỉ thử khi máy
          không pha và tải đã sẵn sàng.
        </p>
      </OutputTest>
      <OutputTest
        output="heater"
        title="Kiểm tra SSR gia nhiệt"
        intro="Chỉ thử tín hiệu GPIO5 khi tải điện trở gia nhiệt đã ngắt. Lệnh ON tự hết sau 2 giây."
        startLabel="Thử SSR 2 giây"
        onRun={run}
      />
      <MessageLine id="test-result" className="wide" message={result} />
    </div>
  );
}

interface OutputTestProps {
  output: Output;
  title: string;
  intro: string;
  startLabel: string;
  onRun: (output: Output, action: 'start' | 'stop') => void;
  children?: ComponentChildren;
}

function OutputTest({ output, title, intro, startLabel, onRun, children }: OutputTestProps) {
  const active = status.value?.tests?.[`${output}_active`];
  const live = online.value === true && active === true;
  // Firmware without a heater test does not report its state.
  const known = output === 'valve' || active !== undefined;
  const canStart = online.value === true && known && !stale.value && !occupied.value;
  // Stop stays available while disconnected and from an outdated page too.
  const canStop = status.value !== null && !testPending.value && (known || stale.value);

  let state = 'Chưa đọc được';
  if (online.value === false) state = 'Không đọc được · mất kết nối';
  else if (online.value) state = active ? 'ON · đang thử' : 'OFF';

  return (
    <section>
      <h2>{title}</h2>
      <p>{intro}</p>
      <div className="row">
        <span>Lệnh điều khiển</span>
        <b id={`${output}-state`} role="status" className={live ? 'warn' : ''}>{state}</b>
      </div>
      {children}
      <button
        id={`${output}-start`}
        className={`main ${live ? 'live' : ''}`}
        disabled={!canStart}
        onClick={() => onRun(output, 'start')}
      >
        {startLabel}
      </button>
      <button id={`${output}-stop`} disabled={!canStop} onClick={() => onRun(output, 'stop')}>Dừng / OFF</button>
    </section>
  );
}
