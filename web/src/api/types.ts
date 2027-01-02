/** Answers of the board. The firmware side is get_status() in main/web_server.cpp. */
export interface Status {
  version: string;
  /** Identifies the exact firmware; absent before v1.7. */
  build?: string;
  target: string;
  name: string;
  /** What mDNS really answers to: `name`, or with a suffix when it was taken. */
  hostname: string;
  /** Address of another board with the same name, or empty. */
  name_peer: string;
  /** This browser is on the board's own setup network. */
  setup: boolean;
  /** Sent only on the setup network. */
  password?: string;
  password_required: boolean;
  wifi: Wifi;
  update: Update;
  tests: Tests;
  telemetry: Telemetry;
}

export interface Wifi {
  state: 'unconfigured' | 'connecting' | 'connected' | 'disconnected';
  ssid: string;
  ip: string;
  error: string;
}

export interface Update {
  state: 'idle' | 'checking' | 'current' | 'available' | 'installing' | 'restarting' | 'failed';
  progress: number;
  latest: string;
  error: string;
  rolled_back: string;
}

export interface Tests {
  supported: boolean;
  valve_active?: boolean;
  heater_active?: boolean;
  /** A command was accepted but has not reached its output yet. */
  pending?: boolean;
}

export type Output = 'valve' | 'heater';

export interface Telemetry {
  cpu_count?: number;
  core0_load_percent?: number | null;
  core1_load_percent?: number | null;
  heap_used_bytes: number;
  heap_total_bytes: number;
  flash?: { chip_bytes?: number; image_bytes?: number; slot_remaining_bytes?: number };
}

export interface Network {
  ssid: string;
  rssi: number;
  secured: boolean;
}
