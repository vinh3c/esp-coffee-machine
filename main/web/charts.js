// Telemetry of the last minute and its two canvas charts.
const telemetryWindow = 60000;
const telemetryHistory = [];

// Amber marks high load only; red stays reserved for faults.
const HIGH_CPU = 70, HIGH_MEMORY = 80, HIGH_FLASH = 90;
const theme = name => getComputedStyle(document.documentElement).getPropertyValue(name).trim();

function recordSample(sample) {
  const time = performance.now();
  telemetryHistory.push({ time, ...sample });
  while (telemetryHistory.length > 64 || telemetryHistory[0].time < time - telemetryWindow) telemetryHistory.shift();
  return time;
}

function drawGrid(ctx, width, height, rows) {
  ctx.clearRect(0, 0, width, height);
  ctx.fillStyle = theme('--cell');
  for (let row = 0; row <= rows; row++) ctx.fillRect(0, Math.min(height - 2, row * height / rows), width, 2);
}

// CPU load as piano roll notes: one column per sample, one half per core.
// Core 0 notes are solid and Core 1 notes hollow, so color is not needed.
function drawRoll(canvas, now, keys) {
  const ctx = canvas.getContext('2d');
  if (!ctx) return;
  const { width, height } = canvas;
  const rows = 12, rowHeight = height / rows, slot = width * 2000 / telemetryWindow;
  drawGrid(ctx, width, height, rows);
  let before = null;
  for (const sample of telemetryHistory) {
    const right = width * (1 - (now - sample.time) / telemetryWindow);
    const span = before === null ? slot : Math.max(6, Math.min(slot, width * (sample.time - before) / telemetryWindow));
    before = sample.time;
    const note = span / keys.length;
    keys.forEach((key, core) => {
      const value = sample[key];
      if (!Number.isFinite(value)) return;
      const y = height - (Math.round(value / 100 * (rows - 1)) + 1) * rowHeight;
      const color = theme(value >= HIGH_CPU ? '--warn' : core ? '--core1' : '--accent');
      const x = right - span + core * note;
      if (core) {
        ctx.strokeStyle = color;
        ctx.lineWidth = 3;
        ctx.strokeRect(x + 1.5, y + 2.5, Math.max(2, note - 4), rowHeight - 5);
      } else {
        ctx.fillStyle = color;
        ctx.fillRect(x, y + 1, Math.max(3, note - 2), rowHeight - 2);
      }
    });
  }
}

function drawTelemetry(canvas, now, series) {
  const ctx = canvas.getContext('2d');
  if (!ctx) return;
  const { width, height } = canvas;
  drawGrid(ctx, width, height, 4);
  for (const [key, high] of series) {
    let previous = null;
    for (const sample of telemetryHistory) {
      const value = sample[key];
      if (!Number.isFinite(value)) {
        previous = null;
        continue;
      }
      const x = 5 + (width - 10) * (1 - (now - sample.time) / telemetryWindow);
      const y = 5 + (height - 10) * (1 - value / 100);
      ctx.fillStyle = theme(value >= high ? '--warn' : '--accent');
      // Stepped line, broken when samples are missing.
      if (previous !== null && sample.time - previous.time <= 7000) {
        ctx.fillRect(previous.x, previous.y - 2, x - previous.x, 4);
        ctx.fillRect(x - 2, Math.min(y, previous.y), 4, Math.abs(y - previous.y));
      }
      ctx.fillRect(x - 5, y - 5, 10, 10);
      previous = { time: sample.time, x, y };
    }
  }
}
