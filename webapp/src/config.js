// Shared BLE GATT UUIDs — must match firmware/include/ble_uuids.h
export const BLE_UUIDS = {
  SERVICE:    '12345678-1234-5678-1234-56789abcdef0',
  TIME_SYNC:  '12345678-1234-5678-1234-56789abcdef1',
  WEATHER:    '12345678-1234-5678-1234-56789abcdef2',
  NOTIFY:     '12345678-1234-5678-1234-56789abcdef3',
  IMAGE_CTRL: '12345678-1234-5678-1234-56789abcdef4',
  IMAGE_DATA: '12345678-1234-5678-1234-56789abcdef5',
  GPS_DATA:   '12345678-1234-5678-1234-56789abcdef6',
};

export const NOTIF_CANVAS_W = 300; // Full notification body width (300x120)
export const NOTIF_CANVAS_H = 120; // Right side 120x120 = content, Left side = From + caption
export const BLE_CHUNK_SIZE = 240; // Fast & safe chunk size for BLE MTU 512

export const OPENWEATHER_API_KEY = import.meta.env.VITE_OPENWEATHER_API_KEY || '';

export const FIREBASE_CONFIG = {
  apiKey: import.meta.env.VITE_FIREBASE_API_KEY || '',
  authDomain: import.meta.env.VITE_FIREBASE_AUTH_DOMAIN || '',
  databaseURL: import.meta.env.VITE_FIREBASE_DATABASE_URL || '',
  projectId: import.meta.env.VITE_FIREBASE_PROJECT_ID || '',
  storageBucket: import.meta.env.VITE_FIREBASE_STORAGE_BUCKET || '',
  messagingSenderId: import.meta.env.VITE_FIREBASE_MESSAGING_SENDER_ID || '',
  appId: import.meta.env.VITE_FIREBASE_APP_ID || '',
};

export const KMUTT_DEFAULT_GPS = {
  lat: 13.6513,
  lng: 100.4964,
};
