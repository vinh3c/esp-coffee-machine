"""Browser checks against a simulated device, without touching hardware.

Run: uv run fw web, then
     uv run --no-project --with playwright python tests/web/check_ui.py
Uses installed Microsoft Edge; no browser download is needed on Windows.
"""
import base64
import copy
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import threading
import time

from playwright.sync_api import sync_playwright


ROOT = Path(__file__).resolve().parents[2]
WEB = ROOT / "web" / "public"
PAGE = (ROOT / "web" / "dist" / "index.html").read_text(encoding="utf-8")


def filled(name="coffee", version="0.0.0-dev", build=""):
    """The page as the firmware serves it, with the board name and version filled in."""
    return PAGE.replace("__NAME__", name).replace("__VERSION__", version).replace("__BUILD__", build)


HTML = filled()
BASE_STATUS = {
    "version": "0.0.0-dev", "name": "coffee", "hostname": "coffee", "name_peer": "", "target": "esp32-s3", "setup": False,
    "password_required": True,
    "wifi": {"state": "connected", "ssid": "Bench Wi-Fi", "ip": "192.168.1.50", "error": ""},
    "update": {"state": "current", "latest": "", "progress": 0, "error": "", "rolled_back": ""},
    "tests": {"supported": True, "valve_active": False, "heater_active": False},
    "control": {"period_us": 10000, "cycles": 1000, "missed_periods": 0, "work_deadline_misses": 0},
    "telemetry": {
        "cpu_count": 2, "core0_load_percent": 20, "core1_load_percent": 35,
        "heap_used_bytes": 128 * 1024, "heap_total_bytes": 256 * 1024,
        "flash": {"chip_bytes": 4 * 1024**2, "image_bytes": 1024**2, "slot_remaining_bytes": 512 * 1024},
    },
}


def serve_file(route, path):
    """Answer the requests for the favicon and the home screen icons."""
    name = path.split("?", 1)[0].lstrip("/")
    if not name.endswith((".png", ".ico")):
        return False
    route.fulfill(content_type="image/x-icon" if name.endswith(".ico") else "image/png",
                  body=(WEB / name).read_bytes())
    return True


def check(browser, viewport):
    context = browser.new_context(viewport=viewport)
    context.add_init_script("localStorage.setItem('password', 'bench-password');")
    page = context.new_page()
    errors = []
    page.on("pageerror", lambda error: errors.append(str(error)))
    state = copy.deepcopy(BASE_STATUS)
    requests = []
    offline = False
    expires = {"valve": 0, "heater": 0}

    def serve(route):
        request = route.request
        path = request.url.split("coffee.local", 1)[1]
        if path == "/":
            route.fulfill(content_type="text/html", body=HTML)
            return
        if serve_file(route, path):
            return
        if offline:
            route.abort()
            return
        if path == "/api/status":
            state["control"]["cycles"] += 200
            for output, deadline in expires.items():
                state["tests"][f"{output}_active"] = time.monotonic() < deadline
            body = state
        elif path == "/api/networks":
            body = []
        elif path in ("/api/tests/valve", "/api/tests/heater"):
            assert request.headers.get("x-device-password") == "bench-password"
            action = request.post_data_json["action"]
            output = path.rsplit("/", 1)[-1]
            requests.append((output, action))
            expires[output] = time.monotonic() + 2 if action == "start" else 0
            body = {}
        else:
            raise AssertionError(f"Unexpected request: {path}")
        route.fulfill(content_type="application/json", body=json.dumps(body))

    page.route("http://coffee.local/**", serve)
    page.goto("http://coffee.local/")
    page.wait_for_function("document.querySelector('#version').textContent === '0.0.0-dev'")
    assert page.locator("#page-dashboard").is_visible()
    assert "Chưa tích hợp cảm biến" in page.locator("#page-dashboard").inner_text()
    page.get_by_role("link", name="Settings", exact=True).click()
    page.locator("#page-settings").wait_for()
    assert page.locator("#device-target").inner_text() == "ESP32-S3"
    assert page.locator("#core0-load").inner_text() == "20%"
    assert page.locator("#core1-legend").is_visible()
    assert page.locator("#core1-load").inner_text() == "35%"
    assert "Core 0 và Core 1" in page.locator("#cpu-chart").get_attribute("aria-label")
    assert not page.locator("#page-dashboard").is_visible()
    assert page.locator("#check").is_visible()
    page.locator("#wifi").evaluate("element => element.open = true")
    page.locator("#ssid").fill("Unsaved network")
    page.get_by_role("link", name="Function Tests", exact=True).click()
    page.locator("#valve-start").click()
    page.wait_for_function("document.querySelector('#valve-state').textContent.startsWith('ON')")
    assert page.locator("#valve-start").is_disabled()
    assert page.locator("#upload").is_disabled()
    page.locator("#valve-stop").click()
    page.wait_for_function("document.querySelector('#valve-state').textContent === 'OFF'")
    assert requests == [("valve", "start"), ("valve", "stop")]
    page.locator("#valve-start").click()
    page.wait_for_function("!document.querySelector('#valve-start').disabled", timeout=7000)
    assert page.locator("#valve-state").inner_text() == "OFF"
    page.locator("#heater-start").click()
    page.wait_for_function("document.querySelector('#heater-state').textContent.startsWith('ON')")
    assert page.locator("#valve-start").is_disabled()
    assert page.locator("#upload").is_disabled()
    page.locator("#heater-stop").click()
    page.wait_for_function("document.querySelector('#heater-state').textContent === 'OFF'")
    assert requests[-2:] == [("heater", "start"), ("heater", "stop")]
    state["update"]["state"] = "installing"
    page.wait_for_function("document.querySelector('#valve-start').disabled", timeout=5000)
    assert page.locator("#valve-stop").is_enabled()
    assert page.locator("#heater-start").is_disabled()
    assert page.locator("#heater-stop").is_enabled()
    state["update"]["state"] = "current"
    page.wait_for_function("!document.querySelector('#valve-start').disabled", timeout=5000)
    offline = True
    page.wait_for_function("!document.querySelector('#offline').hidden", timeout=5000)
    assert page.locator("#valve-start").is_disabled()
    assert "mất kết nối" in page.locator("#valve-state").inner_text()
    offline = False
    page.wait_for_function("document.querySelector('#offline').hidden", timeout=5000)
    page.get_by_role("link", name="Settings", exact=True).click()
    assert page.locator("#ssid").input_value() == "Unsaved network"
    page.reload()
    page.wait_for_function("document.querySelector('#version').textContent === '0.0.0-dev'")
    page.locator("#page-settings").wait_for()
    state["setup"] = True
    state["password"] = "bench-password"
    state["wifi"]["state"] = "unconfigured"
    page.goto("http://coffee.local/")
    page.wait_for_url("**/#settings")
    page.locator("#page-settings").wait_for()
    page.get_by_role("link", name="Function Tests", exact=True).click()
    assert page.evaluate("document.documentElement.scrollWidth <= innerWidth")
    assert not errors, errors
    if viewport["width"] == 360:
        screenshot = ROOT / ".cache" / "web-tests" / "function-tests-mobile.png"
        screenshot.parent.mkdir(parents=True, exist_ok=True)
        page.screenshot(path=str(screenshot), full_page=True)
    context.close()


def check_setup(browser):
    """First Wi-Fi setup, then password changes and an update from the home network."""
    state = copy.deepcopy(BASE_STATUS)
    state.update(setup=True, password="printed-password")
    state["wifi"] = {"state": "unconfigured", "ssid": "", "ip": "", "error": ""}
    posts = []

    def serve(route):
        request = route.request
        path = request.url.split(".local", 1)[1]
        if path == "/":
            route.fulfill(content_type="text/html", body=HTML)
        elif serve_file(route, path):
            return
        elif path == "/api/status":
            route.fulfill(json=state)
        elif path == "/api/networks":
            route.fulfill(json=[{"ssid": "Home", "rssi": -40, "secured": True},
                                {"ssid": "Cafe", "rssi": -60, "secured": False}])
        else:
            posts.append((path, request.post_data_json))
            refused = path == "/api/password" and len(request.post_data_json["password"]) in range(1, 8)
            route.fulfill(status=400 if refused else 200, json={"error": "invalid_password"} if refused else {})

    page = browser.new_page(viewport={"width": 390, "height": 844})
    problems = []
    page.on("pageerror", lambda error: problems.append(str(error)))
    page.on("dialog", lambda dialog: dialog.accept())
    page.route("http://coffee.local/**", serve)
    page.goto("http://coffee.local/")
    page.wait_for_url("**/#settings")

    # The form opens by itself and lists the networks.
    page.locator("#pick").wait_for()
    assert page.locator("#pick option").all_inner_texts() == [
        "Chọn mạng tìm thấy…", "Home", "Cafe (không mật khẩu)"]
    assert page.locator("#newpass").input_value() == "printed-password"
    assert page.locator("#p-section").is_hidden() and page.locator("#connected").is_hidden()
    page.locator("#pick").select_option("Home")
    assert page.locator("#ssid").input_value() == "Home"
    page.locator("#wpass").fill("home-secret")
    page.locator("#newpass").fill("short")
    page.locator("#connect").click()
    page.wait_for_function("document.querySelector('#w-error').textContent.includes('8–32')")
    assert posts == [("/api/password", {"password": "short"})], posts
    page.locator("#newpass").fill("my-own-password")
    page.locator("#connect").click()
    page.wait_for_function("document.querySelector('#w-text').textContent.startsWith('đang kết nối Home')")
    assert page.locator("#w-error").is_hidden()
    assert posts[1:] == [("/api/password", {"password": "my-own-password"}),
                         ("/api/wifi", {"ssid": "Home", "password": "home-secret"})], posts
    state["password"] = "my-own-password"
    state["wifi"].update(state="disconnected", ssid="Home", error="wrong_password")
    page.wait_for_function("document.querySelector('#w-error').textContent === 'Sai mật khẩu Wi-Fi.'")
    state["wifi"].update(state="connected", ip="192.168.1.50", error="")
    page.locator("#connected").wait_for()
    connected = page.locator("#connected").inner_text()
    for value in ["Home", "http://coffee.local", "http://192.168.1.50", "my-own-password"]:
        assert value in connected, connected

    # The same page on the home network.
    state["setup"] = False
    del state["password"]
    page.locator("#p-section").wait_for()
    page.get_by_text("Mật khẩu trang web: đang bật", exact=True).click()
    posts.clear()
    for value, answer in [("short", "8–32 ký tự"), ("another-password", "Đã lưu mật khẩu mới."), ("", "Đã bỏ mật khẩu.")]:
        page.locator("#p-new").fill(value)
        page.locator("#p-form button").click()
        page.wait_for_function("t => document.querySelector('#p-result').textContent.includes(t)", arg=answer)
    assert [body["password"] for _, body in posts] == ["short", "another-password", ""]

    posts.clear()
    state["update"].update(state="available", latest="v9.9")
    page.locator("#install").click()
    assert page.locator("#install").inner_text() == "Cập nhật lên v9.9"
    state["update"].update(state="installing", progress=40)
    page.wait_for_function("document.querySelector('#u-text').textContent.includes('40%')")
    assert page.locator("#bar").evaluate("bar => bar.value") == 40
    assert posts == [("/api/update/install", {"version": "v9.9"})], posts
    state["update"].update(state="restarting")
    page.wait_for_function("document.querySelector('#u-text').textContent.startsWith('Cài xong')")
    state["update"].update(state="current")
    page.wait_for_function("document.querySelector('#u-text').textContent.startsWith('Máy đã khởi động lại')")
    assert not problems, problems
    page.close()


def check_single_core(browser):
    state = copy.deepcopy(BASE_STATUS)
    state["target"] = "esp32-c3"
    telemetry = state["telemetry"]
    telemetry["cpu_count"] = 1
    telemetry.pop("core1_load_percent")
    telemetry["heap_total_bytes"] = 192 * 1024
    telemetry["flash"]["chip_bytes"] = 8 * 1024**2
    page = browser.new_page()
    page.add_init_script("""
        window.hollowNotes = false;
        const strokeRect = CanvasRenderingContext2D.prototype.strokeRect;
        CanvasRenderingContext2D.prototype.strokeRect = function(...box) {
            if (this.canvas.id === 'cpu-chart') window.hollowNotes = true;
            return strokeRect.apply(this, box);
        };
    """)
    page.route("http://coffee.local/", lambda route: route.fulfill(content_type="text/html", body=HTML))
    page.route("http://coffee.local/*.*?*",
               lambda route: serve_file(route, route.request.url.split(".local", 1)[1]))
    page.route("http://coffee.local/api/status", lambda route: route.fulfill(json=state))
    page.goto("http://coffee.local/#settings")
    page.wait_for_function("document.querySelector('#version').textContent === '0.0.0-dev'")
    assert page.locator("#device-target").inner_text() == "ESP32-C3"
    assert page.locator("#core0-load").inner_text() == "20%"
    assert not page.locator("#core1-legend").is_visible()
    assert "Core 1" not in page.locator("#cpu-chart").get_attribute("aria-label")
    assert not page.evaluate("window.hollowNotes")
    assert "128 / 192 KiB" in page.locator("#heap-usage").inner_text()
    assert page.locator("#flash-chip").inner_text() == "8 MiB"
    page.get_by_text("Cập nhật từ file .bin", exact=True).click()
    assert page.locator("#file-label").inner_text() == "File firmware (esp32-c3.bin)"
    page.close()


def check_names(browser, viewport):
    """Renaming, a refused name, and both ways a duplicate shows up."""
    label = "iphone" if viewport["width"] < 500 else "desktop"
    state = copy.deepcopy(BASE_STATUS)
    state["password_required"] = False
    posted = []

    def serve(route):
        request = route.request
        path = request.url.split(".local", 1)[1]
        if path == "/":
            route.fulfill(content_type="text/html", body=filled(state["name"], state["version"]))
        elif serve_file(route, path):
            return
        elif path == "/api/status":
            state["control"]["cycles"] += 200
            route.fulfill(json=state)
        elif path == "/api/name":
            name = request.post_data_json["name"]
            posted.append(name)
            if name == "taken":
                route.fulfill(status=409, json={"error": "name_taken", "ip": "192.168.1.60"})
            else:
                state["name"] = state["hostname"] = name
                route.fulfill(json={})
        else:
            raise AssertionError(f"Unexpected request: {path}")

    def shot(name):
        path = ROOT / ".cache" / "web-tests" / f"name-{name}-{label}.png"
        path.parent.mkdir(parents=True, exist_ok=True)
        page.screenshot(path=str(path), full_page=True)
        assert page.evaluate("document.documentElement.scrollWidth <= innerWidth")

    def app_title():
        return page.locator('meta[name="apple-mobile-web-app-title"]').get_attribute("content")

    page = browser.new_page(viewport=viewport)
    errors = []
    page.on("pageerror", lambda error: errors.append(str(error)))
    page.route("http://coffee.local/**", serve)
    page.goto("http://coffee.local/#settings")
    page.wait_for_function("document.querySelector('#n-name').value === 'coffee'")
    assert page.title() == "coffee · Máy cà phê"
    assert not page.locator("#name-conflict").is_visible()
    for invalid in ["Coffee", "-a", "a-", "cà-phê", "a b"]:
        page.locator("#n-name").fill(invalid)
        page.locator("#n-save").click()
        page.wait_for_function("document.querySelector('#n-result').textContent.startsWith('Tên chưa hợp lệ')")
    assert not posted
    page.locator("#n-name").fill("taken")
    page.locator("#n-save").click()
    page.wait_for_function("document.querySelector('#n-result').textContent.includes('192.168.1.60')")
    assert page.locator("#board-name").text_content() == "Máy cà phê"
    page.locator("#n-name").fill("coffee-dev")
    page.locator("#n-save").click()
    page.wait_for_function("document.querySelector('#sys-name').textContent === 'coffee-dev'")
    assert posted == ["taken", "coffee-dev"]
    assert page.title() == "coffee-dev · Máy cà phê" and app_title() == "coffee-dev"
    links = page.locator("#n-result a")
    assert [links.nth(i).get_attribute("href") for i in range(2)] == [
        "http://coffee-dev.local/", "http://192.168.1.50/"]
    shot("renamed")

    # mDNS gave this board a suffix: Settings shows the address that really answers.
    state["hostname"] = "coffee-dev-2"
    page.get_by_role("link", name="Dashboard", exact=True).click()
    page.wait_for_function("!document.querySelector('#notices').hidden", timeout=5000)
    assert page.locator("#board-name").text_content() == "Máy cà phê"
    assert not page.locator("#name-conflict").is_visible()
    page.locator("#notices a").click()
    banner = page.locator("#name-conflict")
    banner.wait_for()
    assert page.locator("#board-name").text_content() == "Máy cà phê"
    assert "Trùng tên “coffee-dev”" in banner.inner_text()
    links = banner.locator("a")
    assert [links.nth(i).get_attribute("href") for i in range(2)] == [
        "http://coffee-dev-2.local/", "http://192.168.1.50/"]
    shot("suffixed")

    # This board kept the name, but another one announces the same.
    state["hostname"] = "coffee-dev"
    state["name_peer"] = "192.168.1.60"
    page.wait_for_function("document.querySelector('#name-conflict').textContent.includes('192.168.1.60')",
                           timeout=5000)
    assert "có thể mở nhầm máy" in banner.inner_text()
    assert banner.locator("a").get_attribute("href") == "http://192.168.1.50/"
    shot("peer")
    state["name_peer"] = ""
    page.wait_for_function("document.querySelector('#name-conflict').hidden", timeout=5000)
    assert not errors, errors
    page.close()


def check_theme(browser):
    """Machine state, load colors and touch targets follow what the API reported."""
    state = copy.deepcopy(BASE_STATUS)
    offline = False

    def serve(route):
        path = route.request.url.split(".local", 1)[1]
        if path == "/":
            route.fulfill(content_type="text/html", body=HTML)
        elif serve_file(route, path):
            return
        elif offline:
            route.abort()
        else:
            route.fulfill(json=state)

    page = browser.new_page(viewport={"width": 390, "height": 844}, reduced_motion="reduce")
    page.route("http://coffee.local/**", serve)

    def log_has(*texts):
        page.wait_for_function(
            "texts => texts.every(t => document.querySelector('#log').textContent.includes(t))",
            arg=list(texts), timeout=7000)

    page.goto("http://coffee.local/")
    log_has("Lệnh van TẮT", "Lệnh gia nhiệt TẮT", "Cảm biến nhiệt độ CHƯA CÓ")
    # Control loop diagnostics stay in the API and out of every tab.
    state["control"].update(missed_periods=3, work_deadline_misses=2)
    page.wait_for_timeout(4500)
    everything = page.evaluate("document.querySelector('main').textContent.toLowerCase()")
    for word in ["vòng điều khiển", "lỗi điều khiển", "chu kỳ", "quá hạn"]:
        assert word not in everything, word
    assert page.evaluate("getComputedStyle(document.querySelector('#splash g')).animationName") == "none"
    assert page.locator(".warn:visible").count() == 0
    state["tests"]["heater_active"] = True
    state["telemetry"].update(core0_load_percent=95, heap_used_bytes=240 * 1024)
    log_has("Lệnh gia nhiệt BẬT")
    assert "warn" in page.locator("#core0-load").get_attribute("class")
    assert "warn" in page.locator("#heap-bar").get_attribute("class")
    offline = True
    log_has("Kết nối với máy MẤT", "Lệnh van KHÔNG RÕ", "Lệnh gia nhiệt KHÔNG RÕ")
    assert page.locator("#link-state").inner_text() == "mất kết nối"
    assert "OK" not in page.locator("#log").inner_text()
    offline = False
    log_has("Kết nối với máy OK")
    for name in ["dashboard", "settings", "tests"]:
        page.evaluate("name => { location.hash = name; }", name)
        page.locator(f"#page-{name}").wait_for()
        page.evaluate("document.querySelectorAll('details').forEach(d => d.open = true)")
        small = page.evaluate("""() => [...document.querySelectorAll('button, nav a, summary, input, select')]
            .filter(e => e.offsetParent && e.getBoundingClientRect().height < 44).map(e => e.outerHTML)""")
        assert not small, small
    page.close()


# Everything a screenshot or screen reader picks up from the page as currently shown.
VISIBLE_CONTENT = """() => {
    const found = [], walk = element => {
        if (getComputedStyle(element).display === 'none') return;
        for (const name of ['title', 'aria-label', 'alt', 'placeholder', 'href', 'src']) {
            if (element.hasAttribute(name)) found.push(element.getAttribute(name));
        }
        if ('value' in element) found.push(String(element.value));
        for (const node of element.childNodes) {
            if (node.nodeType === 3) found.push(node.textContent);
            else if (node.nodeType === 1) walk(node);
        }
    };
    walk(document.body);
    return found.join('\\n');
}"""


def check_dashboard_privacy(browser, viewport):
    """The Dashboard gets shared: no network or board details, in any state."""
    state = copy.deepcopy(BASE_STATUS)
    state.update(name="bep-nha-an", hostname="bep-nha-an", version="v9.8.7-gfeedbee")
    state["wifi"].update(ssid="Nha An 5G", ip="192.168.77.31")
    state["update"].update(state="available", latest="v9.9.9")
    secrets = ["bep-nha-an", "Nha An 5G", "192.168.77.", ".local", "v9.8.7", "feedbee", "v9.9.9", "ESP32"]
    offline = False

    def serve(route):
        path = route.request.url.split(".local", 1)[1]
        if path == "/":
            route.fulfill(content_type="text/html", body=filled(state["name"], state["version"]))
        elif serve_file(route, path):
            return
        elif offline:
            route.abort()
        else:
            state["control"]["cycles"] += 200
            route.fulfill(json=state)

    page = browser.new_page(viewport=viewport)
    # Counts the samples in the newest drawing of the memory chart.
    page.add_init_script("""
        window.heapMarks = 0;
        const { clearRect, fillRect } = CanvasRenderingContext2D.prototype;
        CanvasRenderingContext2D.prototype.clearRect = function(...box) {
            if (this.canvas.id === 'heap-chart') heapMarks = 0;
            return clearRect.apply(this, box);
        };
        CanvasRenderingContext2D.prototype.fillRect = function(x, y, width, height) {
            if (this.canvas.id === 'heap-chart' && width === 10 && height === 10) heapMarks++;
            return fillRect.call(this, x, y, width, height);
        };
    """)
    page.route("http://coffee.local/**", serve)

    def assert_private():
        content = page.evaluate(VISIBLE_CONTENT)
        assert "Shot đang pha" in content
        leaked = [secret for secret in secrets if secret.lower() in content.lower()]
        assert not leaked, (leaked, content)

    page.goto("http://coffee.local/")
    page.wait_for_function("!document.querySelector('#notices').hidden")
    assert_private()
    assert "Có bản cập nhật mới" in page.locator("#notices").inner_text()
    # The tab title still tells two boards apart.
    assert page.title() == "bep-nha-an · Máy cà phê"
    offline = True
    page.wait_for_function("!document.querySelector('#offline').hidden", timeout=7000)
    assert_private()
    offline = False
    state.update(hostname="bep-nha-an-2", name_peer="192.168.77.99")
    page.wait_for_function("document.querySelector('#notices').textContent.includes('cảnh báo')", timeout=7000)
    assert_private()
    # History recorded on the Dashboard is there when Settings opens.
    page.wait_for_timeout(4500)
    page.locator("#notices a").first.click()
    page.locator("#system").wait_for()
    assert page.evaluate("heapMarks") >= 4
    system = page.locator("#system").inner_text()
    for value in ["bep-nha-an", "http://bep-nha-an-2.local", "Nha An 5G", "192.168.77.31",
                  "v9.8.7-gfeedbee", "ESP32-S3"]:
        assert value in system, value
    page.close()


def check_fixed_header(browser, viewport):
    """Header and tab bar sit at the same place on every tab and in every state."""
    state = copy.deepcopy(BASE_STATUS)
    state.update(name="bep-nha-an", hostname="bep-nha-an")
    offline = False

    def serve(route):
        path = route.request.url.split(".local", 1)[1]
        if path == "/":
            route.fulfill(content_type="text/html", body=filled(state["name"]))
        elif serve_file(route, path):
            return
        elif offline:
            route.abort()
        else:
            state["control"]["cycles"] += 200
            route.fulfill(json=state)

    page = browser.new_page(viewport=viewport)
    page.route("http://coffee.local/**", serve)
    page.goto("http://coffee.local/")
    page.wait_for_function("document.querySelector('#version').textContent !== '…'")
    measure = """() => [...document.querySelectorAll('header, #cup, h1, #link-state, nav, nav a')].map(e => {
        const box = e.getBoundingClientRect();
        // The status text changes; its box must not.
        return [box.x, box.y, box.width, box.height].map(v => Math.round(v * 10) / 10);
    }).concat([[document.querySelector('h1').textContent, scrollY]])"""
    boxes = {}

    def record(state_name, scroll):
        for tab in ["Dashboard", "Settings", "Function Tests", "Dashboard"]:
            page.get_by_role("link", name=tab, exact=True).click()
            page.wait_for_function("scroll => scrollY === scroll", arg=scroll)
            boxes[f"{state_name}, {tab}"] = page.evaluate(measure)

    record("connected", 0)
    offline = True
    page.wait_for_function("!document.querySelector('#offline').hidden", timeout=7000)
    record("disconnected", 0)
    offline = False
    page.wait_for_function("document.querySelector('#offline').hidden", timeout=7000)
    first = boxes["connected, Dashboard"]
    different = {key: value for key, value in boxes.items() if value != first}
    assert not different, (first, different)
    assert first[-1][0] == "Máy cà phê", first[-1]
    header, state_box, title = first[0], first[3], first[2]
    assert title[0] + page.evaluate("document.querySelector('h1').scrollWidth") <= state_box[0] + 0.5
    assert page.evaluate("document.documentElement.scrollWidth <= innerWidth")
    # Scrolled a little, with the tab bar still in view: switching keeps the position.
    page.evaluate("scrollTo(0, 60)")
    before = None
    for tab in ["Settings", "Function Tests", "Dashboard"]:
        page.get_by_role("link", name=tab, exact=True).click()
        current = page.evaluate(measure)
        assert current[-1][1] == 60 and (before is None or current == before), (tab, current, before)
        before = current
    print(f"  header {header}, tab bar {first[4]} at {viewport['width']}px")
    page.close()


def check_stale_page(browser):
    """A page from another firmware reloads once, waits when busy, and cannot switch outputs on."""
    state = copy.deepcopy(BASE_STATUS)
    state["password_required"] = False
    state["version"] = "v1.0"
    served = {"version": "v1.0"}  # Which firmware's page "/" returns.
    loads, posts, held = [], [], []

    def serve(route):
        request = route.request
        path = request.url.split(".local", 1)[1]
        if path == "/":
            if request.is_navigation_request():  # Not the download before a reload.
                loads.append(served["version"])
            route.fulfill(content_type="text/html", body=filled(version=served["version"]))
        elif serve_file(route, path):
            return
        elif path == "/api/status":
            state["control"]["cycles"] += 200
            route.fulfill(json=state)
        elif path == "/api/firmware":
            held.append(route)  # Answered later: the upload is in progress.
        elif path.startswith("/api/tests/"):
            posts.append((path.rsplit("/", 1)[-1], request.post_data_json["action"]))
            route.fulfill(json={})
        else:
            route.fulfill(json=[] if path == "/api/networks" else {})

    def flash(version, page_too=True):
        state["version"] = version
        if page_too:
            served["version"] = version

    def open_page(context, hash=""):
        page = context.new_page()
        page.on("dialog", lambda dialog: dialog.accept())
        page.route("http://coffee.local/**", serve)
        page.goto("http://coffee.local/" + hash)
        page.wait_for_function("document.querySelector('#version').textContent !== '…'")
        return page

    def shows(page, version):
        page.wait_for_function(
            "v => document.querySelector('meta[name=firmware-version]')?.content === v "
            "&& document.querySelector('#version').textContent === v", arg=version, timeout=8000)

    def settle(page):
        page.wait_for_timeout(4500)

    # The version changes while the page is open, then drops back to an older one.
    context = browser.new_context(viewport={"width": 390, "height": 844})
    page = open_page(context)
    flash("v1.1")
    shows(page, "v1.1")
    flash("v1.0")
    shows(page, "v1.0")
    assert loads == ["v1.0", "v1.1", "v1.0"], loads
    context.close()

    # Back from the background: checked at once, without waiting for the timer.
    for event in ["document.dispatchEvent(new Event('visibilitychange'))",
                  "window.dispatchEvent(new PageTransitionEvent('pageshow', {persisted: true}))",
                  "window.dispatchEvent(new Event('focus'))"]:
        flash("v1.0")
        context = browser.new_context()
        page = context.new_page()
        page.add_init_script("""
            const later = window.setTimeout;
            // A suspended app runs no timers: only the events may poll.
            window.setTimeout = (task, delay, ...rest) => delay >= 1000 ? 0 : later(task, delay, ...rest);
        """)
        page.route("http://coffee.local/**", serve)
        page.goto("http://coffee.local/")
        page.wait_for_function("document.querySelector('#version').textContent === 'v1.0'")
        flash("v1.1")
        page.wait_for_timeout(2500)
        assert page.locator("#version").text_content() == "v1.0"
        page.evaluate(event)
        shows(page, "v1.1")
        context.close()

    # The reload still gets the old page: no loop, a button, and no output commands.
    flash("v1.0")
    loads.clear()
    context = browser.new_context()
    page = open_page(context)
    flash("v2.0", page_too=False)
    page.wait_for_function("!document.querySelector('#stale').hidden", timeout=8000)
    settle(page)
    assert loads == ["v1.0", "v1.0"], loads
    notice = page.locator("#stale").inner_text()
    assert "Tải lại" in notice and "v2.0" not in notice and "v1.0" not in notice
    page.get_by_role("link", name="Function Tests", exact=True).click()
    assert page.locator("#valve-start").is_disabled() and page.locator("#heater-start").is_disabled()
    assert page.locator("#valve-stop").is_enabled() and page.locator("#heater-stop").is_enabled()
    page.locator("#heater-stop").click()
    page.wait_for_timeout(300)
    assert posts == [("heater", "stop")], posts
    served["version"] = "v2.0"
    page.locator("#reload").click()
    shows(page, "v2.0")
    context.close()

    # A start pressed before the next poll is checked against the device first.
    posts.clear()
    flash("v1.0")
    context = browser.new_context()
    page = open_page(context, "#tests")
    page.wait_for_function("!document.querySelector('#valve-start').disabled")
    flash("v1.1")
    page.locator("#valve-start").click()
    shows(page, "v1.1")
    assert posts == [], posts
    context.close()

    # Typing, an active test and an upload each hold the reload back.
    flash("v1.0")
    loads.clear()
    context = browser.new_context()
    page = open_page(context, "#settings")
    page.locator("#n-name").fill("half-typ")
    flash("v1.1")
    page.wait_for_function("!document.querySelector('#stale').hidden", timeout=8000)
    settle(page)
    assert loads == ["v1.0"] and page.locator("#n-name").input_value() == "half-typ"
    page.locator("#n-name").fill("coffee")
    page.locator("#n-name").blur()
    shows(page, "v1.1")
    context.close()

    flash("v1.0")
    loads.clear()
    context = browser.new_context()
    page = open_page(context, "#tests")
    state["tests"]["valve_active"] = True
    flash("v1.1")
    page.wait_for_function("!document.querySelector('#stale').hidden", timeout=8000)
    settle(page)
    assert loads == ["v1.0"] and page.locator("#valve-stop").is_enabled()
    state["tests"]["valve_active"] = False
    shows(page, "v1.1")
    context.close()

    flash("v1.0")
    loads.clear()
    context = browser.new_context()
    page = open_page(context, "#settings")
    page.get_by_text("Cập nhật từ file .bin", exact=True).click()
    page.locator("#file").set_input_files(files=[{"name": "esp32-s3.bin",
                                                 "mimeType": "application/octet-stream", "buffer": b"x" * 64}])
    page.locator("#upload").click()
    page.wait_for_timeout(500)
    flash("v1.1")
    page.evaluate("window.dispatchEvent(new Event('focus'))")
    settle(page)
    assert loads == ["v1.0"] and len(held) == 1, (loads, held)
    held.pop().fulfill(status=202, json={})
    shows(page, "v1.1")
    context.close()


def check_home_screen(browser):
    """App metadata, and content clear of the notch and home bar in both orientations."""
    manifest = json.loads((WEB / "manifest.webmanifest").read_text(encoding="utf-8"))
    assert manifest["display"] == "standalone" and manifest["start_url"] == "/"
    assert manifest["short_name"] == "__NAME__" and "__NAME__" in manifest["name"]
    assert {"192x192", "512x512"} <= {icon["sizes"] for icon in manifest["icons"]}
    assert any(icon.get("purpose") == "maskable" for icon in manifest["icons"])
    assert (WEB / "favicon.ico").read_bytes().startswith(b"\0\0\1\0")
    background = manifest["background_color"]
    assert manifest["theme_color"] == background and f'name="theme-color" content="{background}"' in HTML
    assert 'rel="icon" href="/favicon.ico?v=' in HTML and 'href="/apple-touch-icon.png?v=' in HTML
    for icon in manifest["icons"]:
        path, version = icon["src"].split("?v=")
        assert version.isdigit()
        data = (WEB / path.lstrip("/")).read_bytes()
        size = int.from_bytes(data[16:20], "big"), int.from_bytes(data[20:24], "big")
        assert data.startswith(b"\x89PNG") and "{}x{}".format(*size) == icon["sizes"]
    layouts = [((390, 844), {"top": 0, "right": 0, "bottom": 34, "left": 0}),
               ((844, 390), {"top": 0, "right": 47, "bottom": 21, "left": 47}),
               ((390, 844), {"top": 47, "right": 0, "bottom": 34, "left": 0})]
    for (width, height), insets in layouts:
        page = browser.new_page(viewport={"width": width, "height": height})
        page.route("http://coffee.local/", lambda route: route.fulfill(content_type="text/html", body=HTML))
        page.route("http://coffee.local/*.*?*",
                   lambda route: serve_file(route, route.request.url.split(".local", 1)[1]))
        page.route("http://coffee.local/api/**", lambda route: route.fulfill(json=BASE_STATUS))
        page.goto("http://coffee.local/")
        padding = """() => { const s = getComputedStyle(document.querySelector('main'));
            return [s.paddingTop, s.paddingRight, s.paddingBottom, s.paddingLeft]; }"""
        assert page.evaluate(padding) == ["20px", "16px", "40px", "16px"]
        page.context.new_cdp_session(page).send("Emulation.setSafeAreaInsetsOverride", {"insets": insets})
        expected = [20 + insets["top"], max(16, insets["right"]),
                    40 + insets["bottom"], max(16, insets["left"])]
        assert page.evaluate(padding) == [f"{value}px" for value in expected]
        assert page.evaluate("document.documentElement.scrollWidth <= innerWidth")
        shot = ROOT / ".cache" / "web-tests" / f"home-screen-{width}-{insets['top']}.png"
        shot.parent.mkdir(parents=True, exist_ok=True)
        page.screenshot(path=str(shot))
        page.close()


def check_startup_image(browser):
    """Safari gets startup images of the exact screen size; the installed app skips that work."""
    for standalone, expected in [("false", [[1170, 2532], [2532, 1170]]), ("true", []), ("undefined", [])]:
        context = browser.new_context(viewport={"width": 390, "height": 844},
                                      screen={"width": 390, "height": 844}, device_scale_factor=3)
        page = context.new_page()
        errors = []
        page.on("pageerror", lambda error: errors.append(str(error)))
        page.add_init_script(f"Object.defineProperty(navigator, 'standalone', {{ value: {standalone} }})")
        page.route("http://coffee.local/", lambda route: route.fulfill(content_type="text/html", body=HTML))
        page.route("http://coffee.local/*.*?*",
                   lambda route: serve_file(route, route.request.url.split(".local", 1)[1]))
        page.route("http://coffee.local/api/**", lambda route: route.fulfill(json=BASE_STATUS))
        page.goto("http://coffee.local/")
        page.wait_for_function("document.querySelector('#cup').naturalWidth > 0")
        sizes = page.evaluate("""() => Promise.all(
            [...document.querySelectorAll('link[rel=apple-touch-startup-image]')].map(async link => {
                const image = new Image();
                image.src = link.href;
                await image.decode();
                return [image.naturalWidth, image.naturalHeight];
            }))""")
        assert sizes == expected, (standalone, sizes)
        if expected:
            data = page.locator("link[rel=apple-touch-startup-image]").first.get_attribute("href")
            shot = ROOT / ".cache" / "web-tests" / "startup-image.png"
            shot.parent.mkdir(parents=True, exist_ok=True)
            shot.write_bytes(base64.b64decode(data.split(",", 1)[1]))
            page.screenshot(path=str(shot.with_name("startup-page.png")))
        assert not errors, errors
        context.close()


def check_stored_page(browser):
    """With a real HTTP cache: opens without the device, updates in the background, then reloads."""
    state = copy.deepcopy(BASE_STATUS)
    state.update(password_required=False, build="aaa")
    online, page_allowed, power_off = threading.Event(), threading.Event(), threading.Event()
    online.set()
    page_allowed.set()
    pages = []  # (build, answer) for each request of "/" that reached the device.

    class Device(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"  # Like the device; browsers ignore ETag in HTTP/1.0.

        def log_message(self, *args):
            pass

        def answer(self, code, kind, body, **headers):
            self.send_response(code)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            for key, value in headers.items():
                self.send_header(key.replace("_", "-"), value)
            self.end_headers()
            self.wfile.write(body)

        def do_POST(self):
            self.answer(200, "application/json", b"{}")

        def do_GET(self):
            online.wait(20)
            if power_off.is_set():  # Also on connections that were still open.
                self.close_connection = True
            elif self.path == "/":
                page_allowed.wait(20)
                build = state["build"]
                tag = f'"{build}-{state["name"]}"'
                known = tag in self.headers.get("If-None-Match", "")
                pages.append((build, 304 if known else 200))
                body = b"" if known else filled(state["name"], state["version"], build).encode()
                self.answer(304 if known else 200, "text/html; charset=utf-8", body,
                            ETag=tag, Cache_Control="private, max-age=31536000")
            elif self.path.startswith("/apple-touch-icon.png?v="):
                self.answer(200, "image/png", (WEB / "apple-touch-icon.png").read_bytes(),
                            Cache_Control="public, max-age=31536000")
            elif self.path == "/api/status":
                self.answer(200, "application/json", json.dumps(state).encode(), Cache_Control="no-store")
            else:
                self.answer(404, "text/plain", b"")

    server = ThreadingHTTPServer(("127.0.0.1", 0), Device)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    context = browser.new_context()

    def open_page():
        page = context.new_page()
        page.goto(f"http://127.0.0.1:{server.server_port}/", wait_until="commit")
        return page

    def linked(page):
        page.wait_for_function("document.querySelector('#link-state')?.textContent === 'đã kết nối'")

    def built(page, build):
        page.wait_for_function(
            "b => document.querySelector('meta[name=firmware-build]')?.content === b", arg=build)

    try:
        page = open_page()
        linked(page)
        page.close()
        assert pages == [("aaa", 200)], pages

        # The device does not answer yet, but the page is already there.
        online.clear()
        page = open_page()
        built(page, "aaa")
        assert page.locator("#link-state").inner_text() == "đang kết nối"
        assert page.locator("#splash").is_visible()
        online.set()
        linked(page)
        page.locator("#splash").wait_for(state="hidden")
        assert len(pages) == 1, pages

        # Same version, other build: the page stays usable until the new one is stored.
        page_allowed.clear()
        state["build"] = "bbb"
        page.wait_for_timeout(3000)
        built(page, "aaa")
        assert page.locator("#stale").is_hidden()
        page_allowed.set()
        built(page, "bbb")
        linked(page)
        assert pages[1] == ("bbb", 200) and all(answer == 304 for _, answer in pages[2:]), pages
        page.close()

        # The stored page is now the new one.
        count = len(pages)
        page = open_page()
        built(page, "bbb")
        linked(page)
        assert len(pages) == count, pages

        # Renaming refreshes the stored page without a reload.
        page.evaluate("window.kept = true")
        state["name"] = state["hostname"] = "bep"
        page.wait_for_timeout(3500)
        assert page.evaluate("window.kept") and len(pages) == count + 1, pages
        page.close()
        page = open_page()
        page.wait_for_function("document.title.startsWith('bep')")
        assert len(pages) == count + 1, pages
        page.close()

        # The board is switched off: nothing answers any more.
        power_off.set()
        server.shutdown()
        server.server_close()
        asked = len(pages)
        started = time.monotonic()
        page = open_page()
        page.get_by_text("Shot đang pha").wait_for()
        page.wait_for_function("document.querySelector('#cup').naturalWidth > 0")
        opened = time.monotonic() - started
        assert opened < 1.5, opened
        print(f"  opened in {opened * 1000:.0f} ms with the board off")
        page.wait_for_function("document.querySelector('#link-state').textContent === 'mất kết nối'",
                               timeout=7000)
        page.locator("#splash").wait_for(state="hidden")
        page.get_by_role("link", name="Settings", exact=True).click()
        page.locator("#page-settings").wait_for()
        assert len(pages) == asked, pages
    finally:
        online.set()
        page_allowed.set()
        context.close()
        server.shutdown()


if __name__ == "__main__":
    with sync_playwright() as playwright:
        browser = playwright.chromium.launch(channel="msedge", headless=True)
        try:
            for viewport in [{"width": 960, "height": 800}, {"width": 390, "height": 844}, {"width": 360, "height": 800}]:
                check(browser, viewport)
                print(f"Browser checks passed at {viewport['width']}px")
            for viewport in [{"width": 390, "height": 844}, {"width": 1280, "height": 800}]:
                check_names(browser, viewport)
                print(f"Browser checks passed for board names at {viewport['width']}px")
            check_theme(browser)
            print("Browser checks passed for the theme")
            for viewport in [{"width": 390, "height": 844}, {"width": 1280, "height": 800}]:
                check_dashboard_privacy(browser, viewport)
                print(f"Browser checks passed for a shareable Dashboard at {viewport['width']}px")
            for viewport in [{"width": 360, "height": 800}, {"width": 390, "height": 844},
                             {"width": 1280, "height": 800}]:
                check_fixed_header(browser, viewport)
                print(f"Browser checks passed for a fixed header at {viewport['width']}px")
            check_stale_page(browser)
            print("Browser checks passed for pages left open across firmware versions")
            check_stored_page(browser)
            print("Browser checks passed for the stored page and background updates")
            check_setup(browser)
            print("Browser checks passed for Wi-Fi setup, passwords and updates")
            check_single_core(browser)
            print("Browser checks passed for single-core telemetry")
            check_startup_image(browser)
            print("Browser checks passed for home screen startup images")
            check_home_screen(browser)
            print("Browser checks passed for home screen metadata and safe areas")
        finally:
            browser.close()
