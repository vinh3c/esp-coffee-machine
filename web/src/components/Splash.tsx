import { online } from '../stores/device';

/** Circles around the middle of a 200 x 200 picture. Dots are at [degrees, size]. */
export const ORBITS = [
  { radius: 96, color: '--accent', dots: [[-60, 5], [115, 2.5]] },
  { radius: 74, color: '--data', dots: [[-35, 4], [70, 2]] },
  { radius: 48, color: '--accent', dots: [[20, 3.5]] },
];
export const CORE_RADIUS = 28;
export const CORE_MARK = 'M88 100h24M100 88v24';
export const TITLE = 'MÁY CÀ PHÊ';
export const SUBTITLE = 'КОФЕ-МАШИНА / 1984';

export const dotPosition = (radius: number, degrees: number) => {
  const angle = (degrees * Math.PI) / 180;
  return { x: 100 + radius * Math.cos(angle), y: 100 + radius * Math.sin(angle) };
};

/** Shown for exactly as long as the first request takes. */
export function Splash() {
  return (
    <div id="splash" className={online.value === null ? '' : 'done'}>
      <svg viewBox="0 0 200 200" fill="none" aria-hidden="true">
        {ORBITS.map(({ radius, color, dots }) => (
          <g key={radius}>
            <circle cx="100" cy="100" r={radius} style={{ stroke: `var(${color})` }} stroke-opacity=".3" />
            {dots.map(([degrees, size]) => {
              const { x, y } = dotPosition(radius, degrees);
              return <circle key={degrees} cx={x.toFixed(1)} cy={y.toFixed(1)} r={size} style={{ fill: `var(${color})` }} />;
            })}
          </g>
        ))}
        <circle cx="100" cy="100" r={CORE_RADIUS} style={{ stroke: 'var(--accent)' }} stroke-width="2.5" />
        <path d={CORE_MARK} style={{ stroke: 'var(--accent)' }} stroke-opacity=".6" />
      </svg>
      <p className="splash-title" aria-hidden="true">{TITLE}</p>
      <p className="splash-sub" aria-hidden="true">{SUBTITLE}</p>
      <div className="splash-bar" aria-hidden="true" />
      <p className="splash-state" role="status">Đang kết nối với máy…</p>
    </div>
  );
}
