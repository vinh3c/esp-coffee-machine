"""Browser checks against a simulated device, without touching hardware.

Run: uv run --no-project --with playwright python tests/web/check_ui.py
Uses installed Microsoft Edge; no browser download is needed on Windows.
"""
import copy
import json
from pathlib import Path
import time

from playwright.sync_api import sync_playwright


ROOT = Path(__file__).resolve().parents[2]
WEB = ROOT / "main" / "web"
HTML = (WEB / "index.html").read_text(encoding="utf-8")
BASE_STATUS = {
    "version": "0.0.0-dev", "hostname": "coffee", "target": "esp32-s3", "setup": False,
    "password_required": True,
    "wifi": {"state": "connected", "ssid": "Bench Wi-Fi", "ip": "192.168.1.50", "error": ""},
    "update": {"state": "current", "latest": "", "progress": 0, "error": "", "rolled_back": ""},
    "tests": {"valve_active": False, "heater_active": False},
    "telemetry": {
        "cpu_count": 2, "core0_load_percent": 20, "core1_load_percent": 35,
        "heap_used_bytes": 128 * 1024, "heap_total_bytes": 256 * 1024,
        "flash": {"chip_bytes": 4 * 1024**2, "image_bytes": 1024**2, "slot_remaining_bytes": 512 * 1024},
    },
}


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
        if path.startswith("/favicon.ico?"):
            route.fulfill(content_type="image/x-icon", body=(WEB / "favicon.ico").read_bytes())
            return
        if offline:
            route.abort()
            return
        if path == "/api/status":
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
    assert page.locator("#device-target").inner_text() == "ESP32-S3"
    assert page.locator("#core0-load").inner_text() == "20%"
    assert page.locator("#core1-legend").is_visible()
    assert page.locator("#core1-load").inner_text() == "35%"
    assert "Core 0 và Core 1" in page.locator("#cpu-chart").get_attribute("aria-label")
    assert "Chưa tích hợp cảm biến" in page.locator("#page-dashboard").inner_text()
    page.get_by_role("link", name="Settings", exact=True).click()
    assert page.locator("#page-settings").is_visible()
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
    assert page.locator("#page-settings").is_visible()
    state["setup"] = True
    state["password"] = "bench-password"
    state["wifi"]["state"] = "unconfigured"
    page.goto("http://coffee.local/")
    page.wait_for_url("**/#settings")
    assert page.locator("#page-settings").is_visible()
    page.get_by_role("link", name="Function Tests", exact=True).click()
    assert page.evaluate("document.documentElement.scrollWidth <= innerWidth")
    assert not errors, errors
    if viewport["width"] == 360:
        screenshot = ROOT / ".cache" / "web-tests" / "function-tests-mobile.png"
        screenshot.parent.mkdir(parents=True, exist_ok=True)
        page.screenshot(path=str(screenshot), full_page=True)
    context.close()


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
        window.dashedCPU = false;
        const setDash = CanvasRenderingContext2D.prototype.setLineDash;
        CanvasRenderingContext2D.prototype.setLineDash = function(pattern) {
            if (this.canvas.id === 'cpu-chart' && pattern.length) window.dashedCPU = true;
            return setDash.call(this, pattern);
        };
    """)
    page.route("http://coffee.local/", lambda route: route.fulfill(content_type="text/html", body=HTML))
    page.route("http://coffee.local/api/status", lambda route: route.fulfill(json=state))
    page.goto("http://coffee.local/")
    page.wait_for_function("document.querySelector('#version').textContent === '0.0.0-dev'")
    assert page.locator("#device-target").inner_text() == "ESP32-C3"
    assert page.locator("#core0-load").inner_text() == "20%"
    assert not page.locator("#core1-legend").is_visible()
    assert "Core 1" not in page.locator("#cpu-chart").get_attribute("aria-label")
    assert not page.evaluate("window.dashedCPU")
    assert "128 / 192 KiB" in page.locator("#heap-usage").inner_text()
    assert page.locator("#flash-chip").inner_text() == "8 MiB"
    page.get_by_role("link", name="Settings", exact=True).click()
    page.get_by_text("Cập nhật từ file .bin", exact=True).click()
    assert page.locator("#file-label").inner_text() == "File firmware (esp32-c3.bin)"
    page.close()


def check_home_screen(browser):
    """App metadata, and content clear of the notch and home bar in both orientations."""
    manifest = json.loads((WEB / "manifest.webmanifest").read_text(encoding="utf-8"))
    assert manifest["display"] == "standalone" and manifest["start_url"] == "/"
    assert {"192x192", "512x512"} <= {icon["sizes"] for icon in manifest["icons"]}
    assert any(icon.get("purpose") == "maskable" for icon in manifest["icons"])
    assert (WEB / "favicon.ico").read_bytes().startswith(b"\0\0\1\0")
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


if __name__ == "__main__":
    with sync_playwright() as playwright:
        browser = playwright.chromium.launch(channel="msedge", headless=True)
        try:
            for viewport in [{"width": 960, "height": 800}, {"width": 390, "height": 844}, {"width": 360, "height": 800}]:
                check(browser, viewport)
                print(f"Browser checks passed at {viewport['width']}px")
            check_single_core(browser)
            print("Browser checks passed for single-core telemetry")
            check_home_screen(browser)
            print("Browser checks passed for home screen metadata and safe areas")
        finally:
            browser.close()
