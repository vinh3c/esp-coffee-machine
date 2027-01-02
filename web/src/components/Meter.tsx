/** A bar for a value that is also written next to it. */
export function Meter({ id, percent, high }: { id: string; percent: number | null; high: number }) {
  const warn = percent !== null && percent >= high;
  return <div id={id} className={`meter ${warn ? 'warn' : ''}`} style={{ '--v': `${percent ?? 0}%` }} aria-hidden="true" />;
}
