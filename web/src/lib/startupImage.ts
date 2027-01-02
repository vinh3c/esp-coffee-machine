/**
 * iOS shows a white screen while a home screen app starts, unless the page had a
 * startup image of exactly the screen size when it was added. Safari draws one here:
 * the splash screen at rest, which the page then continues in motion.
 */
import { CORE_MARK, CORE_RADIUS, dotPosition, ORBITS, SUBTITLE, TITLE } from '../components/Splash';
import { themeColor } from './theme';

/** `standalone` exists only on Apple devices, and is false in Safari itself. */
export function addStartupImages() {
  if ((navigator as { standalone?: boolean }).standalone !== false) return;
  const short = Math.min(screen.width, screen.height), long = Math.max(screen.width, screen.height);
  addImage('portrait', short, long);
  addImage('landscape', long, short);
}

function addImage(orientation: string, width: number, height: number) {
  const canvas = document.createElement('canvas');
  canvas.width = Math.round(width * devicePixelRatio);
  canvas.height = Math.round(height * devicePixelRatio);
  const ctx = canvas.getContext('2d');
  if (!ctx) return;
  ctx.scale(devicePixelRatio, devicePixelRatio);
  // The app starts below the status bar, which is taller on phones without a home button.
  const statusBar = height > width ? (height / width > 2 ? 54 : 20) : 0;
  drawSplash(ctx, width, height, statusBar);

  const link = document.createElement('link');
  link.rel = 'apple-touch-startup-image';
  link.media = `(orientation: ${orientation})`;
  link.href = canvas.toDataURL('image/png');
  document.head.append(link);
}

/** Positions and sizes are those of #splash in style.css. */
function drawSplash(ctx: CanvasRenderingContext2D, width: number, height: number, top: number) {
  const centerX = width / 2, middle = top + (height - top) / 2;
  ctx.fillStyle = themeColor('--bg');
  ctx.fillRect(0, 0, width, height);
  const glow = ctx.createRadialGradient(centerX, middle - 60, 0, centerX, middle - 60, 420);
  glow.addColorStop(0, themeColor('--glow'));
  glow.addColorStop(1, themeColor('--bg'));
  ctx.fillStyle = glow;
  ctx.fillRect(0, 0, width, height);

  ctx.save();
  ctx.translate(centerX - 90, middle - 190);
  ctx.scale(0.9, 0.9);
  for (const { radius, color, dots } of ORBITS) {
    ctx.strokeStyle = ctx.fillStyle = themeColor(color);
    ctx.globalAlpha = 0.3;
    circle(ctx, 100, 100, radius);
    ctx.stroke();
    ctx.globalAlpha = 1;
    for (const [degrees, size] of dots) {
      const { x, y } = dotPosition(radius, degrees);
      circle(ctx, x, y, size);
      ctx.fill();
    }
  }
  ctx.strokeStyle = themeColor('--accent');
  ctx.lineWidth = 2.5;
  circle(ctx, 100, 100, CORE_RADIUS);
  ctx.stroke();
  ctx.globalAlpha = 0.6;
  ctx.lineWidth = 1;
  ctx.stroke(new Path2D(CORE_MARK));
  ctx.restore();

  const font = themeColor('--mono');
  ctx.textBaseline = 'middle';
  ctx.fillStyle = themeColor('--text');
  ctx.font = `700 24px ${font}`;
  drawSpaced(ctx, TITLE, centerX, middle + 36, 6);
  ctx.fillStyle = themeColor('--accent');
  ctx.font = `11px ${font}`;
  drawSpaced(ctx, SUBTITLE, centerX, middle + 64, 3);
  ctx.fillStyle = themeColor('--cell');
  ctx.fillRect(centerX - 100, middle + 96, 200, 2);
}

function circle(ctx: CanvasRenderingContext2D, x: number, y: number, radius: number) {
  ctx.beginPath();
  ctx.arc(x, y, radius, 0, 2 * Math.PI);
}

/** Older Safari has no letterSpacing on a canvas. */
function drawSpaced(ctx: CanvasRenderingContext2D, text: string, centerX: number, y: number, gap: number) {
  const letters = [...text];
  const widths = letters.map(letter => ctx.measureText(letter).width + gap);
  let x = centerX - (widths.reduce((sum, width) => sum + width, 0) - gap) / 2;
  letters.forEach((letter, index) => {
    ctx.fillText(letter, x, y);
    x += widths[index];
  });
}
