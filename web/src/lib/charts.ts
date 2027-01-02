/** The two canvas charts of the last minute. The newest sample is at the right edge. */
import { HIGH_CPU, HIGH_MEMORY, WINDOW_MS, type Sample } from '../stores/telemetry';
import { themeColor } from './theme';

type Draw = (ctx: CanvasRenderingContext2D, samples: Sample[]) => void;

function drawGrid(ctx: CanvasRenderingContext2D, rows: number) {
  const { width, height } = ctx.canvas;
  ctx.clearRect(0, 0, width, height);
  ctx.fillStyle = themeColor('--cell');
  for (let row = 0; row <= rows; row++) ctx.fillRect(0, Math.min(height - 2, (row * height) / rows), width, 2);
}

/** 0 at the left edge, 1 for the newest sample. */
const position = (sample: Sample, samples: Sample[]) =>
  1 - (samples[samples.length - 1].time - sample.time) / WINDOW_MS;

/**
 * CPU load as piano roll notes: one column per sample, one half per core.
 * Core 0 notes are solid and Core 1 notes hollow, so color is not needed.
 */
export const drawCpu = (twoCores: boolean): Draw => (ctx, samples) => {
  const { width, height } = ctx.canvas;
  const rows = 12, rowHeight = height / rows;
  const widest = (width * 2000) / WINDOW_MS;
  drawGrid(ctx, rows);
  samples.forEach((sample, index) => {
    const sinceLast = index ? (width * (sample.time - samples[index - 1].time)) / WINDOW_MS : widest;
    const column = index ? Math.max(6, Math.min(widest, sinceLast)) : widest;
    const loads = twoCores ? [sample.core0, sample.core1] : [sample.core0];
    const note = column / loads.length;
    loads.forEach((load, core) => {
      if (load === null) return;
      const x = width * position(sample, samples) - column + core * note;
      const y = height - (Math.round((load / 100) * (rows - 1)) + 1) * rowHeight;
      const color = themeColor(load >= HIGH_CPU ? '--warn' : core ? '--core1' : '--accent');
      if (core) {
        ctx.strokeStyle = color;
        ctx.lineWidth = 3;
        ctx.strokeRect(x + 1.5, y + 2.5, Math.max(2, note - 4), rowHeight - 5);
      } else {
        ctx.fillStyle = color;
        ctx.fillRect(x, y + 1, Math.max(3, note - 2), rowHeight - 2);
      }
    });
  });
};

/** Memory as a stepped line, broken where samples are missing. */
export const drawHeap: Draw = (ctx, samples) => {
  const { width, height } = ctx.canvas;
  drawGrid(ctx, 4);
  let last: { time: number; x: number; y: number } | null = null;
  for (const sample of samples) {
    if (sample.heap === null) {
      last = null;
      continue;
    }
    const x = 5 + (width - 10) * position(sample, samples);
    const y = 5 + (height - 10) * (1 - sample.heap / 100);
    ctx.fillStyle = themeColor(sample.heap >= HIGH_MEMORY ? '--warn' : '--accent');
    if (last && sample.time - last.time <= 7000) {
      ctx.fillRect(last.x, last.y - 2, x - last.x, 4);
      ctx.fillRect(x - 2, Math.min(y, last.y), 4, Math.abs(y - last.y));
    }
    ctx.fillRect(x - 5, y - 5, 10, 10);
    last = { time: sample.time, x, y };
  }
};
