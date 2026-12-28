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
HTML = (ROOT / "main" / "web" / "index.html").read_text(encoding="utf-8")
BASE_STATUS = {
    "version": "0.0.0-dev", "hostname": "coffee", "setup": False,
    "password_required": True,
    "wifi": {"state": "connected", "ssid": "Bench Wi-Fi", "ip": "192.168.1.50", "error": ""},
    "update": {"state": "current", "latest": "", "progress": 0, "error": "", "rolled_back": ""},
    "tests": {"valve_active": False, "heater_active": False},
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


if __name__ == "__main__":
    with sync_playwright() as playwright:
        browser = playwright.chromium.launch(channel="msedge", headless=True)
        try:
            for viewport in [{"width": 960, "height": 800}, {"width": 360, "height": 800}]:
                check(browser, viewport)
                print(f"Browser checks passed at {viewport['width']}px")
        finally:
            browser.close()
