import { online } from '../stores/device';

export function Header() {
  const state = online.value === null ? 'đang kết nối' : online.value ? 'đã kết nối' : 'mất kết nối';
  return (
    <>
      <header>
        <img id="cup" src="/apple-touch-icon.png?v=3" alt="" width="60" height="60" />
        <div className="title">
          <h1><span id="board-name">Máy cà phê</span></h1>
        </div>
        <span id="link-state" className={online.value === null ? '' : online.value ? 'ok' : 'bad'}>{state}</span>
      </header>
      <p className="ru" lang="ru" aria-hidden="true">КОФЕ-МАШИНА / 1984</p>
    </>
  );
}
