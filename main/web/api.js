// Everything that talks to the board. Nothing here touches the page.
const ERRORS = {
  release_not_found: 'Không tìm thấy file firmware của bo này trong bản phát hành.',
  download_failed: 'Không tải được từ GitHub. Kiểm tra Internet rồi thử lại.',
  release_changed: 'Bản phát hành vừa thay đổi. Hãy kiểm tra lại.',
  invalid_image: 'File không phải firmware hợp lệ của máy này.',
  upload_failed: 'Tải file lên bị gián đoạn.',
  flash_failed: 'Không ghi được bộ nhớ flash.',
  out_of_memory: 'Máy không đủ bộ nhớ. Khởi động lại rồi thử lại.',
  busy: 'Máy đang bận. Thử lại sau vài giây.',
  wrong_password: 'Sai mật khẩu Wi-Fi.',
  not_found: 'Không thấy mạng này. Máy chỉ dùng được Wi-Fi 2.4 GHz.',
  unsupported_security: 'Kiểu bảo mật của mạng này không được hỗ trợ (cần WPA2 trở lên).',
  failed: 'Không kết nối được Wi-Fi này.',
  invalid: 'Thông tin chưa hợp lệ. Mật khẩu Wi-Fi cần 8–64 ký tự.',
  password: 'Sai mật khẩu trang web.',
  invalid_name: 'Tên chưa hợp lệ. Chỉ dùng chữ thường không dấu, số, dấu gạch ngang ở giữa, tối đa 27 ký tự.',
  invalid_password: 'Mật khẩu trang web cần 8–32 ký tự, không dấu, không khoảng trắng, hoặc để trống.',
};
const explain = code => ERRORS[code] || 'Có lỗi xảy ra. Thử lại sau.';
const UNREACHABLE = 'Không liên lạc được với máy. Thử lại sau.';

const api = {
  password: (() => { try { return localStorage.getItem('password') || ''; } catch { return ''; } })(),

  remember(value) {
    this.password = value;
    try { localStorage.setItem('password', value); } catch {}
  },

  askPassword(message) {
    const value = prompt(message + ' (đã đặt khi cài Wi-Fi; mật khẩu gốc nằm trong log USB):');
    if (!value) return false;
    this.password = value.trim();
    return true;
  },

  async status() {
    const response = await fetch('/api/status', { cache: 'no-store', signal: AbortSignal.timeout?.(5000) });
    if (!response.ok) throw new Error('status');
    return response.json();
  },

  // A GET without a body, a POST with one. Errors carry the board's error code.
  async call(path, body, timeout) {
    for (;;) {
      const options = { headers: { 'X-Device-Password': this.password } };
      if (timeout) options.signal = AbortSignal.timeout?.(timeout);
      if (body) {
        options.method = 'POST';
        options.headers['Content-Type'] = 'application/json';
        options.body = JSON.stringify(body);
      }
      const response = await fetch(path, options);
      const data = await response.json();
      if (response.status === 401) {
        if (this.askPassword(this.password ? 'Mật khẩu trang web chưa đúng, nhập lại' : 'Nhập mật khẩu trang web')) continue;
        throw new Error('password');
      }
      if (!response.ok) throw Object.assign(new Error(data.error), { data });
      if (this.password) this.remember(this.password);
      return data;
    }
  },

  // Needs no password: it only starts the release check.
  checkForUpdate() {
    return fetch('/api/update/check', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: '{}' });
  },

  // Resolves to an error code, or to nothing once the board has the whole image.
  upload(file, onProgress) {
    return new Promise(resolve => {
      const request = new XMLHttpRequest();
      request.open('POST', '/api/firmware');
      request.setRequestHeader('X-Device-Password', this.password);
      request.upload.onprogress = event => onProgress(Math.round(100 * event.loaded / event.total));
      request.onloadend = () => {
        if (request.status === 202) {
          if (this.password) this.remember(this.password);
          resolve();
          return;
        }
        if (request.status === 401) this.remember('');
        try { resolve(JSON.parse(request.responseText).error || 'upload_failed'); } catch { resolve('upload_failed'); }
      };
      request.send(file);
    });
  },

  // Replaces the browser's stored page, and stores a newer Vue if that page needs
  // one, so that a reload shows it at once.
  async downloadPage() {
    const response = await fetch('/', { cache: 'reload', signal: AbortSignal.timeout?.(15000) });
    if (!response.ok) throw new Error('page');
    const library = (await response.text()).match(/src="(\/vue\.js[^"]*)"/);
    if (library) await (await fetch(library[1])).text();
  },
};
