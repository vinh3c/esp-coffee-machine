import { online, restartingFrom } from '../stores/device';
import { reloadOffered } from '../stores/pageUpdate';

/** Problems that matter on every tab. */
export function Banners() {
  // Silence is expected while the board restarts after an update.
  const offline = online.value === false && restartingFrom.value === null;
  return (
    <>
      <div id="stale" role="alert" hidden={!reloadOffered.value}>
        <p>Trang đã cũ so với máy.</p>
        <button id="reload" className="main" onClick={() => location.reload()}>Tải lại</button>
      </div>
      <p id="offline" className="bad" role="status" hidden={!offline}>
        Mất kết nối với máy. Đang thử lại… <a href="#settings">Xem trong Settings</a>
      </p>
    </>
  );
}
