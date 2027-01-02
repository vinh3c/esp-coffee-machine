// iOS shows a white screen while a home screen app starts, unless the page had a
// startup image of exactly the screen size when it was added. Draw one in Safari:
// a picture of the Dashboard without values, so the app seems open at once.
function drawPreview(ctx, top) {
  const place = rect => [rect.left + scrollX, rect.top + scrollY + top];
  const parts = [...document.querySelectorAll('header, .ru, nav, #page-dashboard .hero')];
  for (const part of parts) {
    for (const box of [part, ...part.querySelectorAll('[aria-current]')]) {
      const style = getComputedStyle(box), rect = box.getBoundingClientRect(), [x, y] = place(rect);
      ctx.fillStyle = style.backgroundColor;
      ctx.fillRect(x, y, rect.width, rect.height);
      ctx.fillStyle = ctx.strokeStyle = style.borderBottomColor;
      const line = parseFloat(style.borderBottomWidth);
      if (parseFloat(style.borderLeftWidth)) ctx.strokeRect(x + .5, y + .5, rect.width - 1, rect.height - 1);
      else if (line) ctx.fillRect(x, y + rect.height - line, rect.width, line);
    }
    const texts = document.createTreeWalker(part, NodeFilter.SHOW_TEXT);
    while (texts.nextNode()) {
      const node = texts.currentNode, parent = node.parentElement, style = getComputedStyle(parent);
      // The connection is not known yet when the app starts.
      if (parent.id === 'link-state') continue;
      ctx.fillStyle = style.color;
      ctx.font = `${style.fontWeight} ${style.fontSize} ${style.fontFamily}`;
      ctx.textBaseline = 'middle';
      // Word by word, so that wrapped lines land where the page has them.
      for (const word of node.data.matchAll(/\S+/g)) {
        const range = document.createRange();
        range.setStart(node, word.index);
        range.setEnd(node, word.index + word[0].length);
        const rect = range.getBoundingClientRect(), [x, y] = place(rect);
        ctx.fillText(word[0], x, y + rect.height / 2);
        if (parent.matches('h2') && !word.index) ctx.fillText('>', place(parent.getBoundingClientRect())[0], y + rect.height / 2);
      }
    }
  }
  const cup = document.getElementById('cup').getBoundingClientRect();
  ctx.drawImage(document.getElementById('cup'), ...place(cup), cup.width, cup.height);
}

function addStartupImages() {
  const short = Math.min(screen.width, screen.height), long = Math.max(screen.width, screen.height);
  for (const [orientation, width, height] of [['portrait', short, long], ['landscape', long, short]]) {
    const canvas = document.createElement('canvas');
    canvas.width = Math.round(width * devicePixelRatio);
    canvas.height = Math.round(height * devicePixelRatio);
    const ctx = canvas.getContext('2d');
    if (!ctx) return;
    ctx.scale(devicePixelRatio, devicePixelRatio);
    ctx.imageSmoothingEnabled = false;
    ctx.fillStyle = theme('--bg');
    ctx.fillRect(0, 0, width, height);
    // The app starts below the status bar, which is taller on phones without a home button.
    if (innerWidth === width && !document.getElementById('page-dashboard').hidden) drawPreview(ctx, long / short > 2 ? 54 : 20);
    else ctx.drawImage(document.getElementById('cup'), (width - 120) / 2, (height - 120) / 2, 120, 120);
    const image = document.createElement('link');
    image.rel = 'apple-touch-startup-image';
    image.media = `(orientation: ${orientation})`;
    image.href = canvas.toDataURL('image/png');
    document.head.append(image);
  }
}
