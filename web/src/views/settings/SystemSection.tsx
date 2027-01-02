import { useMemo } from 'preact/hooks';
import { Chart } from '../../components/Chart';
import { Meter } from '../../components/Meter';
import { Row } from '../../components/Row';
import { drawCpu, drawHeap } from '../../lib/charts';
import { kib, mib, percent, plainKib } from '../../lib/format';
import { online, status } from '../../stores/device';
import { hasTwoCores, HIGH_CPU, HIGH_FLASH, HIGH_MEMORY, percentOf, telemetry } from '../../stores/telemetry';

export function SystemSection() {
  const current = status.value;
  // The network may have changed since the last answer; the board itself has not.
  const wifi = online.value ? current?.wifi : undefined;
  return (
    <section id="system" className="wide">
      <h2>Hệ thống</h2>
      <div className="grid">
        <div className="panel">
          <h3>Thiết bị</h3>
          <Row label="Tên bo" id="sys-name">{current?.name}</Row>
          <Row label="Địa chỉ" id="sys-host">{current?.hostname && `http://${current.hostname}.local`}</Row>
          <Row label="Chip" id="device-target">{current?.target.toUpperCase()}</Row>
          <Row label="Bản firmware" id="sys-version">{current?.version}</Row>
        </div>
        <div className="panel">
          <h3>Mạng</h3>
          <Row label="Wi-Fi (SSID)" id="sys-ssid">{wifi?.ssid}</Row>
          <Row label="Địa chỉ IP" id="sys-ip">{wifi?.ip}</Row>
        </div>
        <CpuPanel />
        <HeapPanel />
        <FlashPanel />
      </div>
    </section>
  );
}

function CpuPanel() {
  const twoCores = hasTwoCores.value;
  const draw = useMemo(() => drawCpu(twoCores), [twoCores]);
  return (
    <div className="panel chart-panel">
      <h3>Tải CPU</h3>
      <div className="row">
        <CoreLoad core={0} load={percentOf(telemetry.value?.core0_load_percent, 100)} />
        {twoCores && <CoreLoad core={1} load={percentOf(telemetry.value?.core1_load_percent, 100)} />}
      </div>
      <Chart id="cpu-chart" draw={draw} label={`Tải CPU Core 0${twoCores ? ' và Core 1' : ''} trong 60 giây gần nhất`} />
      <p className="muted">Màu vàng: tải từ {HIGH_CPU}%.</p>
    </div>
  );
}

function CoreLoad({ core, load }: { core: 0 | 1; load: number | null }) {
  return (
    <span id={`core${core}-legend`} className={`core${core}`}>
      <span className="trace" aria-hidden="true" />Core {core}{' '}
      <b id={`core${core}-load`} className={load !== null && load >= HIGH_CPU ? 'warn' : ''}>{percent(load)}</b>
    </span>
  );
}

function HeapPanel() {
  const { heap_used_bytes: used = 0, heap_total_bytes: total = 0 } = telemetry.value ?? {};
  const heap = percentOf(used, total);
  return (
    <div className="panel chart-panel">
      <h3>Heap RAM nội bộ dùng chung</h3>
      <p id="heap-usage">{heap === null ? '—' : `${plainKib(used)} / ${kib(total)} · ${percent(heap)}`}</p>
      <Meter id="heap-bar" percent={heap} high={HIGH_MEMORY} />
      <Chart id="heap-chart" draw={drawHeap} label="Phần trăm heap RAM đã dùng trong 60 giây gần nhất" />
    </div>
  );
}

function FlashPanel() {
  const { chip_bytes: chip, image_bytes: image, slot_remaining_bytes: remaining } = telemetry.value?.flash ?? {};
  return (
    <div className="panel">
      <h3>Flash</h3>
      <Meter id="flash-bar" percent={percentOf(image, (image ?? NaN) + (remaining ?? NaN))} high={HIGH_FLASH} />
      <Row label="Dung lượng chip" id="flash-chip">{mib(chip)}</Row>
      <Row label="Firmware đang chạy" id="flash-image">{kib(image)}</Row>
      <Row label="Còn lại trong phân vùng này" id="flash-remaining">{kib(remaining)}</Row>
      <p className="muted">
        Phần còn lại chỉ tính trong phân vùng firmware đang chạy. Phân vùng OTA còn lại và các vùng dữ liệu được dành riêng.
      </p>
    </div>
  );
}
