import { status } from '../../stores/device';

/** The last step of Wi-Fi setup: how to reach the board from the home network. */
export function SetupDone() {
  const current = status.value;
  const done = current?.setup && current.wifi.state === 'connected';
  return (
    <section id="connected" hidden={!done}>
      {done && (
        <>
          <h2>Đã vào Wi-Fi</h2>
          <p>Lưu lại địa chỉ và mật khẩu, rồi nối điện thoại về Wi-Fi <b>{current.wifi.ssid}</b>.</p>
          <ToCopy label="Địa chỉ" text={`http://${current.hostname}.local`} />
          <ToCopy label="Hoặc IP" text={`http://${current.wifi.ip}`} />
          <ToCopy label="Mật khẩu trang web" text={current.password || 'không dùng'} />
          <p className="muted">Mạng cài đặt sẽ tự tắt sau khoảng 3 phút.</p>
        </>
      )}
    </section>
  );
}

const ToCopy = ({ label, text }: { label: string; text: string }) => (
  <div className="row"><span>{label}</span><b><code>{text}</code></b></div>
);
