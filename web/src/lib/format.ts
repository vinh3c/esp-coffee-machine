const number = new Intl.NumberFormat('vi-VN', { maximumFractionDigits: 1 });
const KIB = 1024, MIB = 1024 * 1024;
const MISSING = '—';

const size = (bytes: number | undefined, unit: number, name: string) =>
  bytes === undefined ? MISSING : `${number.format(bytes / unit)} ${name}`;

export const kib = (bytes?: number) => size(bytes, KIB, 'KiB');
export const mib = (bytes?: number) => size(bytes, MIB, 'MiB');
export const plainKib = (bytes: number) => number.format(bytes / KIB);
export const percent = (value: number | null) => (value === null ? MISSING : `${number.format(value)}%`);

export const localAddress = (hostname: string) => `http://${hostname}.local/`;
