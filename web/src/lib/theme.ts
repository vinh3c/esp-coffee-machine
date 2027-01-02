/** A color of style.css, for drawing on a canvas. */
export const themeColor = (name: string) =>
  getComputedStyle(document.documentElement).getPropertyValue(name).trim();
