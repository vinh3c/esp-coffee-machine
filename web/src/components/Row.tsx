import type { ComponentChildren } from 'preact';

/** A name on the left and its value on the right. */
export function Row({ label, id, children }: { label: string; id?: string; children: ComponentChildren }) {
  return (
    <div className="row">
      <span>{label}</span>
      <b id={id}>{children || '—'}</b>
    </div>
  );
}
