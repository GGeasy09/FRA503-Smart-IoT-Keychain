import { NOTIF_CANVAS_W, NOTIF_CANVAS_H } from './config.js';

export const PRESET_EMOJIS = [
  '❤️', '😂', '🥰', '👍', '🔥', '🎉',
  '👋', '🥺', '😴', '☕', '🍜', '🚗',
];

// Matches ESP32 COL_BG (0x0841)
const SCREEN_BG_HEX = '#080808';
const RIGHT_SIZE = 120; // Right-side square content area (120x120)
const RIGHT_X = NOTIF_CANVAS_W - RIGHT_SIZE; // 180..300
const LEFT_MAX_W = RIGHT_X - 14; // 166 px left column

function clearCard(canvas) {
  if (canvas.width !== NOTIF_CANVAS_W) canvas.width = NOTIF_CANVAS_W;
  if (canvas.height !== NOTIF_CANVAS_H) canvas.height = NOTIF_CANVAS_H;
  const ctx = canvas.getContext('2d');
  ctx.fillStyle = SCREEN_BG_HEX;
  ctx.fillRect(0, 0, NOTIF_CANVAS_W, NOTIF_CANVAS_H);
  return ctx;
}

function wrapTextLines(ctx, text, maxWidth, maxLines) {
  const raw = (text || '').trim();
  if (!raw) return [];
  const lines = [];
  let current = '';

  for (const ch of Array.from(raw)) {
    if (ch === '\n') {
      lines.push(current);
      current = '';
      continue;
    }
    const next = current + ch;
    if (ctx.measureText(next).width > maxWidth && current.length > 0) {
      lines.push(current);
      current = ch;
    } else {
      current = next;
    }
  }
  if (current) lines.push(current);
  return lines.slice(0, maxLines);
}

function drawLeftSenderAndCaption(ctx, fromName, caption = '') {
  const sender = (fromName || 'Friend').trim().slice(0, 14);

  // "From: <name>" at top-left
  ctx.textAlign = 'left';
  ctx.textBaseline = 'top';
  ctx.fillStyle = '#38bdf8';
  ctx.font = 'bold 14px "Noto Sans Thai", system-ui, sans-serif';
  ctx.fillText('From:', 4, 4);

  ctx.fillStyle = '#fde047'; // Warm yellow for friend's name
  ctx.font = 'bold 18px "Noto Sans Thai", system-ui, sans-serif';
  ctx.fillText(sender, 4, 22, LEFT_MAX_W);

  // Subtle divider line under sender
  ctx.fillStyle = '#253659';
  ctx.fillRect(4, 46, LEFT_MAX_W - 6, 1);

  // Caption text directly underneath From: (wrapped in "")
  if (caption && caption.trim()) {
    ctx.fillStyle = '#ffffff'; // Crisp white for message text
    ctx.font = 'bold 18px "Noto Sans Thai", "Sarabun", system-ui, sans-serif';
    const quoted = `"${caption.trim()}"`;
    const lines = wrapTextLines(ctx, quoted, LEFT_MAX_W - 4, 3);
    lines.forEach((line, idx) => {
      ctx.fillText(line, 4, 52 + idx * 23);
    });
  }
}

/**
 * Text Mode: Left = From: <name>, Right = Message text (same position as photo/emoji)
 */
export function renderTextCard(canvas, text, fromName = 'Friend') {
  const ctx = clearCard(canvas);
  drawLeftSenderAndCaption(ctx, fromName, '');

  // Subtle vertical separator
  ctx.fillStyle = '#253659';
  ctx.fillRect(RIGHT_X - 8, 6, 1, NOTIF_CANVAS_H - 12);

  // Right-side message text (120px wide, centered horizontally & vertically, wrapped in "")
  ctx.fillStyle = '#ffffff';
  ctx.font = 'bold 20px "Noto Sans Thai", "Sarabun", system-ui, sans-serif';
  ctx.textAlign = 'center';
  ctx.textBaseline = 'top';

  const quoted = `"${(text || 'สวัสดี FIBO!').trim()}"`;
  const lines = wrapTextLines(ctx, quoted, RIGHT_SIZE - 6, 4);
  const lineHeight = 25;
  const totalH = lines.length * lineHeight;
  const startY = Math.max(4, Math.floor((NOTIF_CANVAS_H - totalH) / 2));
  const rightCenterX = RIGHT_X + RIGHT_SIZE / 2;

  lines.forEach((line, idx) => {
    ctx.fillText(line, rightCenterX, startY + idx * lineHeight);
  });
}

/**
 * Emoji Mode: Left = From: <name> + Caption underneath, Right = Big 120x120 Emoji
 */
export function renderEmojiCard(canvas, emoji, caption = '', fromName = 'Friend') {
  const ctx = clearCard(canvas);
  drawLeftSenderAndCaption(ctx, fromName, caption);

  ctx.textAlign = 'center';
  ctx.textBaseline = 'middle';
  ctx.font = '82px "Segoe UI Emoji", "Apple Color Emoji", "Noto Color Emoji", sans-serif';
  ctx.fillText(emoji, RIGHT_X + RIGHT_SIZE / 2, NOTIF_CANVAS_H / 2 + 4);
}

/**
 * Image Mode: Left = From: <name> + Caption underneath, Right = 120x120 Photo
 */
export function renderLoadedImageCard(canvas, imgElement, caption = '', fromName = 'Friend') {
  const ctx = clearCard(canvas);
  drawLeftSenderAndCaption(ctx, fromName, caption);

  if (imgElement) {
    const side = Math.min(imgElement.width, imgElement.height);
    const sx = (imgElement.width - side) / 2;
    const sy = (imgElement.height - side) / 2;
    ctx.drawImage(imgElement, sx, sy, side, side, RIGHT_X, 0, RIGHT_SIZE, RIGHT_SIZE);
  }
}

export function loadImageFromFile(file) {
  return new Promise((resolve, reject) => {
    const img = new Image();
    const url = URL.createObjectURL(file);
    img.onload = () => {
      URL.revokeObjectURL(url);
      resolve(img);
    };
    img.onerror = (err) => {
      URL.revokeObjectURL(url);
      reject(err);
    };
    img.src = url;
  });
}

/**
 * Convert HTML5 Canvas RGBA pixels -> RGB565 Little-Endian Uint8Array
 */
export function canvasToRGB565(canvas) {
  const w = canvas.width || NOTIF_CANVAS_W;
  const h = canvas.height || NOTIF_CANVAS_H;
  const ctx = canvas.getContext('2d', { willReadFrequently: true });
  const { data } = ctx.getImageData(0, 0, w, h);

  const out = new Uint8Array(w * h * 2);
  let outIdx = 0;

  for (let i = 0; i < data.length; i += 4) {
    const r = data[i];
    const g = data[i + 1];
    const b = data[i + 2];
    const rgb565 = ((r & 0xf8) << 8) | ((g & 0xfc) << 3) | (b >> 3);
    out[outIdx++] = rgb565 & 0xff;
    out[outIdx++] = (rgb565 >> 8) & 0xff;
  }

  return { bytes: out, width: w, height: h };
}

/**
 * Decode a PNG/WebP data URL (received from Firebase) preserving its dimensions
 */
export function dataUrlToRGB565(dataUrl) {
  return new Promise((resolve, reject) => {
    const img = new Image();
    img.onload = () => {
      const w = img.naturalWidth || NOTIF_CANVAS_W;
      const h = img.naturalHeight || NOTIF_CANVAS_H;
      const offscreen = document.createElement('canvas');
      offscreen.width = w;
      offscreen.height = h;
      const ctx = offscreen.getContext('2d');
      ctx.fillStyle = SCREEN_BG_HEX;
      ctx.fillRect(0, 0, w, h);
      ctx.drawImage(img, 0, 0, w, h);
      resolve(canvasToRGB565(offscreen));
    };
    img.onerror = (err) => reject(err);
    img.src = dataUrl;
  });
}
