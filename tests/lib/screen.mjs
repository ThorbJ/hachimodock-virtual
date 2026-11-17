// Reading the HachimoDock screen in the firmware's own landscape coordinates (640×480): the native panel frame is portrait
// 480×640 with native[row = x][col = 479 − y].

/** Mean brightness 0..255 of a landscape rectangle. */
export function luma(frame, x0 = 0, y0 = 0, x1 = 640, y1 = 480) {
  const { pixels, width } = frame;
  let sum = 0;
  let n = 0;
  for (let y = y0; y < y1; y += 4) {
    for (let x = x0; x < x1; x += 4) {
      const p = pixels[x * width + (width - 1 - y)];
      sum += 0.299 * (((p >> 11) & 31) * 255 / 31) + 0.587 * (((p >> 5) & 63) * 255 / 63) + 0.114 * ((p & 31) * 255 / 31);
      n++;
    }
  }
  return sum / n;
}

// Upstream firmware/README.md "pages and default controls": the pet screen is dark (the pet video); the component centre is
// light with 2×2 cards, the selected card dark brown. Card rectangles measured on screenshots.
export const isPetScreen = (f) => luma(f) < 90;
export const isComponentCentre = (f) => luma(f) > 150;
export const CARDS = [[30, 92, 305, 225], [335, 92, 610, 225], [30, 252, 305, 385], [335, 252, 610, 385]];
/** 1..4: the darkest card is the selected one. */
export function selectedCard(f) {
  const l = CARDS.map((r) => luma(f, ...r));
  return l.indexOf(Math.min(...l)) + 1;
}
/** Largest brightness change of a card between two frames. */
export function cardChange(a, b) {
  return Math.max(...CARDS.map((r) => Math.abs(luma(a, ...r) - luma(b, ...r))));
}
