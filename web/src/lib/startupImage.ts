/**
 * iOS shows a white screen while a home screen app starts, unless the page had a
 * startup image of exactly the screen size when it was added. Safari draws one here:
 * a picture of the Dashboard without values, so the app seems open at once.
 */
import { themeColor } from './theme';

const cupImage = () => document.getElementById('cup') as HTMLImageElement;

/** `standalone` exists only on Apple devices, and is false in Safari itself. */
export function addStartupImages() {
  if ((navigator as { standalone?: boolean }).standalone !== false) return;
  const cup = cupImage();
  if (cup.complete && cup.naturalWidth) addImages();
  else cup.addEventListener('load', addImages, { once: true });
}

function addImages() {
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
  ctx.imageSmoothingEnabled = false;
  ctx.fillStyle = themeColor('--bg');
  ctx.fillRect(0, 0, width, height);

  const dashboard = document.getElementById('page-dashboard')!;
  // The app starts below the status bar, which is taller on phones without a home button.
  if (innerWidth === width && !dashboard.hidden) drawDashboard(ctx, height / width > 2 ? 54 : 20);
  else ctx.drawImage(cupImage(), (width - 120) / 2, (height - 120) / 2, 120, 120);

  const link = document.createElement('link');
  link.rel = 'apple-touch-startup-image';
  link.media = `(orientation: ${orientation})`;
  link.href = canvas.toDataURL('image/png');
  document.head.append(link);
}

/** Copies the frame of the page, moved down by `top`, from where the browser has laid it out. */
function drawDashboard(ctx: CanvasRenderingContext2D, top: number) {
  const place = (rect: DOMRect): [number, number] => [rect.left + scrollX, rect.top + scrollY + top];
  for (const part of document.querySelectorAll('header, .ru, nav, #page-dashboard .hero')) {
    for (const box of [part, ...part.querySelectorAll('[aria-current]')]) drawBox(ctx, box, place);
    const texts = document.createTreeWalker(part, NodeFilter.SHOW_TEXT);
    while (texts.nextNode()) drawWords(ctx, texts.currentNode as Text, place);
  }
  const cup = cupImage().getBoundingClientRect();
  ctx.drawImage(cupImage(), ...place(cup), cup.width, cup.height);
}

type Place = (rect: DOMRect) => [number, number];

function drawBox(ctx: CanvasRenderingContext2D, box: Element, place: Place) {
  const style = getComputedStyle(box), rect = box.getBoundingClientRect(), [x, y] = place(rect);
  ctx.fillStyle = style.backgroundColor;
  ctx.fillRect(x, y, rect.width, rect.height);
  ctx.fillStyle = ctx.strokeStyle = style.borderBottomColor;
  const line = parseFloat(style.borderBottomWidth);
  if (parseFloat(style.borderLeftWidth)) ctx.strokeRect(x + 0.5, y + 0.5, rect.width - 1, rect.height - 1);
  else if (line) ctx.fillRect(x, y + rect.height - line, rect.width, line);
}

/** Word by word, so that wrapped lines land where the page has them. */
function drawWords(ctx: CanvasRenderingContext2D, text: Text, place: Place) {
  const parent = text.parentElement!, style = getComputedStyle(parent);
  // The connection is not known yet when the app starts.
  if (parent.id === 'link-state') return;
  ctx.fillStyle = style.color;
  ctx.font = `${style.fontWeight} ${style.fontSize} ${style.fontFamily}`;
  ctx.textBaseline = 'middle';
  for (const word of text.data.matchAll(/\S+/g)) {
    const range = document.createRange();
    range.setStart(text, word.index);
    range.setEnd(text, word.index + word[0].length);
    const rect = range.getBoundingClientRect(), [x, y] = place(rect);
    ctx.fillText(word[0], x, y + rect.height / 2);
    // The ">" before a heading comes from the style, not from the text.
    if (parent.matches('h2') && word.index === 0) {
      ctx.fillText('>', place(parent.getBoundingClientRect())[0], y + rect.height / 2);
    }
  }
}
