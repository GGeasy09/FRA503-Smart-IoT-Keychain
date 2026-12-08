const STORAGE_KEY = 'smart_keychain_last_gps';

export function saveLastKnownGps(lat, lng) {
  if (!Number.isFinite(lat) || !Number.isFinite(lng) || (lat === 0 && lng === 0)) return;
  const record = {
    lat,
    lng,
    updatedAt: Date.now(),
  };
  localStorage.setItem(STORAGE_KEY, JSON.stringify(record));
}

export function getLastKnownGps() {
  try {
    const raw = localStorage.getItem(STORAGE_KEY);
    if (!raw) return null;
    const parsed = JSON.parse(raw);
    if (Number.isFinite(parsed.lat) && Number.isFinite(parsed.lng)) {
      return parsed;
    }
  } catch {
    // Ignore corrupt localStorage
  }
  return null;
}

export function buildGoogleMapsUrl(lat, lng) {
  return `https://www.google.com/maps?q=${encodeURIComponent(`${lat},${lng}`)}`;
}

export function triggerAntiLossAlertFeedback() {
  // Visual modal only (no sound on BLE disconnect)
}
