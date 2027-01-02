import { useEffect, useRef } from 'preact/hooks';
import { samples, type Sample } from '../stores/telemetry';

interface Props {
  id: string;
  label: string;
  draw: (ctx: CanvasRenderingContext2D, samples: Sample[]) => void;
}

/** A percentage over the last minute. */
export function Chart({ id, label, draw }: Props) {
  const canvas = useRef<HTMLCanvasElement>(null);
  const current = samples.value;

  useEffect(() => {
    const ctx = canvas.current?.getContext('2d');
    if (ctx && current.length) draw(ctx, current);
  }, [current, draw]);

  return (
    <div className="chart">
      <div className="chart-grid">
        <div className="chart-axis" aria-hidden="true"><span>100%</span><span>50%</span><span>0%</span></div>
        <canvas id={id} ref={canvas} width="640" height="192" role="img" aria-label={label} />
      </div>
      <div className="chart-time"><span>60 giây trước</span><span>Hiện tại</span></div>
    </div>
  );
}
