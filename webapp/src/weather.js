import { OPENWEATHER_API_KEY } from './config.js';

const MIN_FETCH_INTERVAL_MS = 10 * 60 * 1000; // 10 minutes
let lastFetchAt = 0;

export async function fetchWeatherForCoords(lat, lng, { force = false } = {}) {
  const now = Date.now();
  if (!force && lastFetchAt > 0 && now - lastFetchAt < MIN_FETCH_INTERVAL_MS) {
    return null;
  }

  if (!OPENWEATHER_API_KEY) {
    // Graceful demo fallback when API key isn't configured yet
    lastFetchAt = now;
    return {
      temp: 32.5,
      hum: 64,
      cond: 'Demo Clear',
      icon: '01d',
      city: 'Bangmod (No Key)',
      isDemo: true,
    };
  }

  const url =
    `https://api.openweathermap.org/data/2.5/weather` +
    `?lat=${encodeURIComponent(lat)}&lon=${encodeURIComponent(lng)}` +
    `&units=metric&appid=${encodeURIComponent(OPENWEATHER_API_KEY)}`;

  const res = await fetch(url);
  if (!res.ok) {
    throw new Error(`OpenWeatherMap HTTP ${res.status}`);
  }

  const json = await res.json();
  lastFetchAt = now;

  return {
    temp: json.main?.temp ?? 0,
    hum: json.main?.humidity ?? 0,
    cond: json.weather?.[0]?.main || 'Clear',
    icon: json.weather?.[0]?.icon || '01d',
    city: json.name || 'Unknown',
    isDemo: false,
  };
}
