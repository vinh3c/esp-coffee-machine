// The page itself: its state, what it derives from the board's status, and the
// actions behind the buttons. The template is in index.html.
const pageMeta = name => document.querySelector(`meta[name="${name}"]`);
const TABS = ['dashboard', 'settings', 'tests'];
const currentTab = () => TABS.includes(location.hash.slice(1)) ? location.hash.slice(1) : 'dashboard';
const number = new Intl.NumberFormat('vi-VN', { maximumFractionDigits: 1 });
const validPercent = value => Number.isFinite(value) && value >= 0 && value <= 100 ? value : null;
const nameAddress = host => `http://${host}.local/`;
const failure = error => ({ text: ERRORS[error.message] || UNREACHABLE, bad: true });

// The firmware that served this page. The browser opens its stored copy at once,
// so the page can be older than the firmware. Development builds share a version;
// the build tells them apart. Firmware from before builds were reported has none.
const PAGE = {
  version: pageMeta('firmware-version').content,
  build: pageMeta('firmware-build').content,
  name: pageMeta('apple-mobile-web-app-title').content,
};
// Each firmware build reloads the page once; after that the button is left.
const RELOAD_KEY = 'reloadedFor';

const App = {
  data() {
    return {
      tab: currentTab(),
      status: null,       // The last answer of /api/status; kept while disconnected.
      online: null,       // Null until the first request ends.
      telemetry: null,    // Null while disconnected.
      // Settings
      nameField: '', shownName: null, savingName: false, nameResult: null,
      note: null,         // Outcome of an update; shown instead of the update state.
      uploading: false, uploadProgress: 0, restartFrom: null,
      wifiOpen: false, networks: null, scanning: false, wifiFailure: null,
      ssid: '', wifiPassword: '', setupPassword: null,
      newPassword: '', passwordResult: null,
      // Function Tests
      testPending: false, testResult: null,
      // A page older than the firmware
      staleShown: false, storedPage: '', downloading: false,
    };
  },

  computed: {
    wifi() { return this.status?.wifi ?? {}; },
    update() { return this.status?.update ?? {}; },
    setup() { return Boolean(this.status?.setup); },
    wifiConnected() { return this.wifi.state === 'connected'; },
    hostUrl() { return this.status?.hostname && `http://${this.status.hostname}.local`; },
    linkState() {
      return this.online === null ? '[ đang kết nối ]' : this.online ? '[ đã kết nối ]' : '[ mất kết nối ]';
    },
    offlineShown() { return this.online === false && this.restartFrom === null; },
    outputActive() { return Boolean(this.status?.tests?.valve_active || this.status?.tests?.heater_active); },
    updating() { return this.uploading || ['installing', 'restarting'].includes(this.update.state); },
    // No new check, update or test may start.
    occupied() { return this.updating || this.update.state === 'checking' || this.outputActive || this.testPending; },
    stale() {
      const { version, build } = this.status ?? {};
      return Boolean(PAGE.version && !PAGE.version.startsWith('__') && version
        && (build ? build !== PAGE.build : version !== PAGE.version));
    },

    // The log covers the coffee machine only; board and network state are in Settings.
    log() {
      if (this.online === null) return [];
      const tests = this.online ? this.status.tests : undefined;
      const output = (text, active) => {
        if (tests?.supported === false) return { text, tag: 'KHÔNG CÓ', kind: 'note' };
        if (active === true) return { text, tag: 'BẬT', kind: 'warn' };
        if (active === false) return { text, tag: 'TẮT', kind: '' };
        return { text, tag: 'KHÔNG RÕ', kind: 'note' };
      };
      return [
        { text: 'kết nối với máy', tag: this.online ? 'OK' : 'MẤT', kind: this.online ? '' : 'bad' },
        { text: 'cảm biến nhiệt độ', tag: 'CHƯA CÓ', kind: 'note' },
        { text: 'cảm biến áp suất', tag: 'CHƯA CÓ', kind: 'note' },
        { text: 'dữ liệu shot', tag: 'CHƯA CÓ', kind: 'note' },
        output('lệnh van', tests?.valve_active),
        output('lệnh gia nhiệt', tests?.heater_active),
      ];
    },

    // Dashboard notices stay generic: the details are in Settings.
    notices() {
      if (!this.online) return [];
      const { name, hostname, name_peer: peer } = this.status, list = [];
      if (name && (hostname !== name || peer)) list.push({ text: 'Máy có cảnh báo thiết bị.', bad: true });
      if (this.update.state === 'available') list.push({ text: 'Có bản cập nhật mới.' });
      else if (['installing', 'restarting'].includes(this.update.state)) list.push({ text: 'Máy đang cập nhật.' });
      return list;
    },

    nameConflict() {
      const { name, hostname, name_peer: peer } = this.status ?? {};
      const renamed = hostname !== name;
      if (!name || (!renamed && !peer)) return null;
      const links = [];
      if (renamed) links.push({ before: 'Máy này đang trả lời ở ', url: nameAddress(hostname) });
      if (this.wifi.ip) links.push({ before: renamed ? ' hoặc ' : '; máy này ở ', url: `http://${this.wifi.ip}/` });
      return {
        text: `Trùng tên “${name}”: ${peer ? `máy ở ${peer}` : 'một thiết bị khác trong mạng'} cũng đang dùng. `
          + (renamed ? '' : `${name}.local có thể mở nhầm máy`),
        links,
        after: '. Đổi tên một máy trong Settings.',
      };
    },

    updateMessage() {
      if (this.uploading) return { text: `Đang tải lên… ${this.uploadProgress}%. Đừng tắt máy.` };
      if (this.note) return this.note;
      const { state, progress, error } = this.update;
      if (state === 'failed') return { text: explain(error), bad: true };
      return { text: {
        checking: 'Đang kiểm tra…',
        current: 'Bạn đang dùng bản mới nhất.',
        available: 'Có bản mới.',
        installing: `Đang cài… ${progress}%. Đừng tắt máy.`,
        restarting: 'Cài xong. Máy đang khởi động lại…',
      }[state] ?? '' };
    },

    wifiText() {
      const { state, ssid } = this.wifi;
      return { connected: ssid, connecting: `đang kết nối ${ssid}…`, disconnected: `mất kết nối ${ssid}`,
               unconfigured: 'chưa cài đặt' }[state] ?? '…';
    },
    wifiProblem() { return this.wifiFailure || (this.wifi.error ? explain(this.wifi.error) : ''); },

    load() {
      const { heap_used_bytes: used, heap_total_bytes: total, flash } = this.telemetry ?? {};
      // The chart keeps its layout while disconnected.
      const layout = this.telemetry ?? this.status?.telemetry ?? {};
      const twoCores = layout.cpu_count === 2
        || (layout.cpu_count === undefined && Object.hasOwn(layout, 'core1_load_percent'));
      const heap = total > 0 ? validPercent(100 * used / total) : null;
      const kib = bytes => number.format(bytes / 1024);
      const image = flash?.image_bytes, free = flash?.slot_remaining_bytes;
      return {
        twoCores, heap,
        core0: validPercent(this.telemetry?.core0_load_percent),
        core1: twoCores ? validPercent(this.telemetry?.core1_load_percent) : null,
        heapText: heap === null ? '—' : `${kib(used)} / ${kib(total)} KiB · ${this.percent(heap)}`,
        flash: image + free > 0 ? validPercent(100 * image / (image + free)) : null,
      };
    },

    outputs() {
      const describe = output => {
        const active = this.status?.tests?.[`${output}_active`];
        const known = output === 'valve' || typeof active === 'boolean';
        return {
          live: Boolean(this.online && active),
          text: this.online === null ? 'Chưa đọc được' : !this.online ? 'Không đọc được · mất kết nối'
            : active ? 'ON · đang thử' : 'OFF',
          canStart: Boolean(this.online && known && !this.stale && !this.occupied),
          // Stop stays available while disconnected and from an outdated page too.
          canStop: Boolean(this.status && !this.testPending && (this.stale || known)),
        };
      };
      return { valve: describe('valve'), heater: describe('heater') };
    },
  },

  methods: {
    percent: value => Number.isFinite(value) ? `${number.format(value)}%` : '—',
    size: (bytes, divisor, unit) => Number.isFinite(bytes) ? `${number.format(bytes / divisor)} ${unit}` : '—',

    // --- Status polling ---

    async refresh() {
      if (this.polling) { this.pollAgain = true; return; }
      this.polling = true;
      clearTimeout(this.pollTimer);
      if (!this.uploading) {
        try {
          this.applyStatus(await api.status());
          this.checkStale();
          if (!this.checked && this.wifiConnected && this.update.state === 'idle'
              && !this.outputActive && !this.testPending && this.tab !== 'tests') {
            this.checked = true;
            await api.checkForUpdate();
          }
        } catch {
          this.online = false;
          this.recordTelemetry(null);
        }
      }
      this.polling = false;
      const delay = this.pollAgain ? 0 : this.update.state === 'installing' ? 1000 : 2000;
      this.pollAgain = false;
      this.pollTimer = setTimeout(this.refresh, delay);
    },

    applyStatus(status) {
      const first = !this.status;
      this.status = status;
      this.online = true;
      this.recordTelemetry(status.telemetry);
      if (status.update.state === 'restarting') {
        this.restartFrom = status.version;
        this.note = null;
      } else if (this.restartFrom !== null) {
        this.note = { text: status.version === this.restartFrom
          ? `Máy đã khởi động lại, đang chạy ${status.version}.` : `Đã cập nhật lên ${status.version}.` };
        this.restartFrom = null;
      } else if (status.update.state === 'installing') {
        this.note = null;
      }
      this.applyName();
      if (status.setup && this.setupPassword === null) this.setupPassword = status.password;
      if (first && !TABS.includes(location.hash.slice(1)) && (status.setup || status.wifi.state === 'unconfigured')) {
        location.hash = 'settings';
      }
      if (!this.wifiOpened && status.wifi.state !== 'connected') {
        this.wifiOpened = this.wifiOpen = true;
        if (status.setup) this.scan();
      }
    },

    // "Add to Home Screen" takes the name from the page.
    applyName() {
      const { name } = this.status;
      if (!name) return;
      document.title = `${name} · Máy cà phê`;
      pageMeta('apple-mobile-web-app-title').content = name;
      // Refill the field only when the stored name changes, not while it is edited.
      if (this.shownName !== name) this.nameField = this.shownName = name;
    },

    recordTelemetry(telemetry) {
      this.telemetry = telemetry ?? null;
      const { heap, core0, core1, twoCores } = this.load;
      const time = recordSample({ heap, core0, core1 });
      drawRoll(this.$refs.cpuChart, time, twoCores ? ['core0', 'core1'] : ['core0']);
      drawTelemetry(this.$refs.heapChart, time, [['heap', HIGH_MEMORY]]);
    },

    // --- Following the firmware version ---

    typing() {
      return this.nameField !== (this.shownName ?? '') || Boolean(this.ssid || this.wifiPassword || this.newPassword)
        || (this.setupPassword !== null && this.setupPassword !== this.status.password)
        || this.$refs.file.files.length > 0
        || Boolean(document.activeElement?.matches('input, select'));
    },

    async downloadPage(key) {
      this.downloading = true;
      try {
        await api.downloadPage();
        this.storedPage = key;
      } catch {
        this.staleShown = this.stale;
      }
      this.downloading = false;
      // After a failure the next poll tries again.
      if (this.storedPage === key && this.online) this.checkStale();
    },

    checkStale() {
      const { stale, status } = this;
      if (!stale) this.staleShown = false;
      const outputBusy = this.testPending || this.outputActive || status.tests?.pending;
      const build = status.build ?? status.version;
      const key = `${build} ${status.name}`;
      // A new board name also changes the page, but needs no reload.
      const outdated = stale || Boolean(status.name && status.name !== PAGE.name);
      // The device answers one request at a time: keep it free for a Stop command.
      if (outdated && this.storedPage !== key && !outputBusy && !this.updating) {
        if (!this.downloading) this.downloadPage(key);
        return;
      }
      if (!stale) return;
      if (outputBusy || this.updating || this.typing() || this.savingName) { this.staleShown = true; return; }
      try {
        if (sessionStorage.getItem(RELOAD_KEY) === build) { this.staleShown = true; return; }
        sessionStorage.setItem(RELOAD_KEY, build);
        sessionStorage.setItem('reloaded', '1');
      } catch { this.staleShown = true; return; } // Without storage a loop could not be noticed.
      location.reload();
    },
    reload: () => location.reload(),

    // --- Settings ---

    async saveName() {
      const name = this.nameField;
      this.nameResult = { text: 'Đang kiểm tra trong mạng…' };
      this.savingName = true;
      try {
        if (!/^[a-z0-9]([a-z0-9-]{0,25}[a-z0-9])?$/.test(name)) throw new Error('invalid_name');
        await api.call('/api/name', { name }, 8000);
        Object.assign(this.status, { name, hostname: name, name_peer: '' });
        this.applyName();
        const links = [{ before: '', url: nameAddress(name) }];
        if (this.wifi.ip) links.push({ before: ' · IP vẫn dùng được: ', url: `http://${this.wifi.ip}/` });
        this.nameResult = { text: 'Đã đổi tên. Địa chỉ mới: ', links };
      } catch (error) {
        this.nameResult = error.message === 'name_taken'
          ? { text: `Tên “${name}” đang được thiết bị ở ${error.data.ip} dùng. Chưa đổi tên.`, bad: true }
          : failure(error);
      }
      this.savingName = false;
    },

    async checkUpdate() {
      this.note = null;
      try {
        await api.call('/api/update/check', {});
        this.update.state = 'checking';
      } catch (error) { this.note = failure(error); }
    },

    async install() {
      const version = this.update.latest;
      if (!confirm(`Cập nhật lên ${version}? Máy sẽ khởi động lại. Đừng cập nhật khi đang pha.`)) return;
      this.note = null;
      try {
        await api.call('/api/update/install', { version });
        this.update.state = 'installing';
      } catch (error) { this.note = failure(error); }
    },

    async upload() {
      const input = this.$refs.file, file = input.files[0];
      if (!file) { this.note = failure({ message: 'invalid_image' }); return; }
      if (!confirm(`Cài ${file.name}? Máy sẽ khởi động lại. Đừng cập nhật khi đang pha.`)) return;
      // Setup clients are trusted by the device; others need the device password.
      if (!this.setup && this.status?.password_required !== false && !api.password
          && !api.askPassword('Nhập mật khẩu trang web')) return;
      this.note = null;
      this.uploadProgress = 0;
      this.uploading = true;
      const error = await api.upload(file, percent => { this.uploadProgress = percent; });
      this.uploading = false;
      if (error) {
        this.note = { text: explain(error), bad: true };
        return;
      }
      input.value = '';
      this.restartFrom = this.status?.version ?? '';
      this.note = { text: 'Cài xong. Máy đang khởi động lại…' };
    },

    async scan() {
      this.scanning = true;
      try {
        this.networks = await api.call('/api/networks');
        this.wifiFailure = null;
      } catch (error) { this.wifiFailure = failure(error).text; }
      this.scanning = false;
    },

    pickNetwork(event) {
      if (!event.target.value) return;
      this.ssid = event.target.value;
      this.$refs.wifiPassword.focus();
    },

    async connect() {
      this.wifiFailure = null;
      try {
        if (this.setup && this.setupPassword !== this.status.password) await this.savePassword(this.setupPassword);
        await api.call('/api/wifi', { ssid: this.ssid, password: this.wifiPassword });
        Object.assign(this.status.wifi, { state: 'connecting', ssid: this.ssid, error: '' });
      } catch (error) { this.wifiFailure = failure(error).text; }
    },

    async savePassword(password) {
      await api.call('/api/password', { password });
      api.remember(password);
      this.status.password = password;
    },

    async changePassword() {
      const value = this.newPassword;
      if (!value && !confirm('Bỏ mật khẩu? Ai trong mạng nhà cũng cập nhật được máy.')) return;
      try {
        await this.savePassword(value);
        this.newPassword = '';
        this.passwordResult = { text: value ? 'Đã lưu mật khẩu mới.' : 'Đã bỏ mật khẩu.' };
      } catch (error) { this.passwordResult = failure(error); }
    },

    // --- Function Tests ---

    async testOutput(output, action) {
      this.testPending = true;
      this.testResult = null;
      try {
        if (action === 'start') {
          // Never switch an output on from a page the firmware has moved past.
          this.status = await api.status();
          if (this.stale) return;
        }
        await api.call(`/api/tests/${output}`, { action }, 5000);
        this.status.tests[`${output}_active`] = action === 'start';
        this.testResult = { text: action === 'start'
          ? 'Đã gửi lệnh ON. Máy tự tắt sau 2 giây, kể cả khi đóng trang hoặc mất Wi-Fi.'
          : 'Đã gửi lệnh OFF.' };
      } catch (error) {
        if (!ERRORS[error.message]) this.online = false;
        this.testResult = failure(error);
      } finally {
        this.testPending = false;
        this.checkStale();
      }
    },
  },

  created() {
    // Not shown anywhere, so not reactive.
    Object.assign(this, { polling: false, pollAgain: false, pollTimer: 0, checked: false, wifiOpened: false });
    // Keep the outcome of an update visible across the automatic reload.
    try {
      if (sessionStorage.getItem('reloaded')) this.note = { text: `Đã tải lại trang theo bản ${PAGE.version}.` };
      sessionStorage.removeItem('reloaded');
    } catch {}
  },

  mounted() {
    window.addEventListener('hashchange', async () => {
      this.tab = currentTab();
      await this.$nextTick();
      // Tabs are only clickable while in view, and then nothing scrolls. After a
      // back gesture from far down a page, return to the tab bar.
      const nav = document.querySelector('nav');
      if (scrollY > nav.offsetTop + nav.offsetHeight) scrollTo(0, nav.offsetTop);
    });
    document.addEventListener('visibilitychange', () => { if (!document.hidden) this.refresh(); });
    window.addEventListener('pageshow', this.refresh);
    window.addEventListener('focus', this.refresh);
    if (navigator.standalone === false) {
      const cup = document.getElementById('cup');
      if (cup.complete && cup.naturalWidth) addStartupImages();
      else cup.addEventListener('load', addStartupImages, { once: true });
    }
    this.refresh();
  },
};

if (window.Vue) {
  const app = Vue.createApp(App);
  Object.assign(app.config.globalProperties, { HIGH_CPU, HIGH_MEMORY, HIGH_FLASH });
  app.mount('#app');
} else {
  // The board did not deliver Vue, for example while it restarts.
  setTimeout(() => location.reload(), 3000);
}
