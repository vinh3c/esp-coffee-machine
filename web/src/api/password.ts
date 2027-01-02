/** The web password, kept by this browser between visits. */
const KEY = 'password';

let password = '';
try { password = localStorage.getItem(KEY) ?? ''; } catch { /* Storage is blocked. */ }

export const getPassword = () => password;

export function rememberPassword(value: string) {
  password = value;
  try { localStorage.setItem(KEY, value); } catch { /* Kept until the page closes. */ }
}

/** Returns false when the user cancels. The password is stored only once the board accepts it. */
export function askPassword(message: string) {
  const value = prompt(`${message} (đã đặt khi cài Wi-Fi; mật khẩu gốc nằm trong log USB):`);
  if (!value) return false;
  password = value.trim();
  return true;
}
