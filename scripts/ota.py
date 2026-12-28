"""Install a local build on a device over the network."""
import getpass
import http.client
import json
import os
import time

HEADER = "X-Device-Password"


def request(host, method, path, body=None, headers=None, timeout=10):
    connection = http.client.HTTPConnection(host, timeout=timeout)
    try:
        connection.request(method, path, body=body, headers=headers or {})
        response = connection.getresponse()
        return response.status, json.loads(response.read())
    finally:
        connection.close()


def update(host, binary, password=None, restart_timeout=90):
    if not binary.is_file():
        raise RuntimeError(f"No firmware at {binary}. Build first.")
    before = request(host, "GET", "/api/status")[1]
    print(f"{host} runs {before['version']}.", flush=True)
    password = password or os.environ.get("FW_DEVICE_PASSWORD", "")
    if not password and before.get("password_required", True):
        password = getpass.getpass("Web password: ")
    # Checked first: the device drops the connection on a rejected upload.
    status, _ = request(host, "GET", "/api/networks", headers={HEADER: password}, timeout=20)
    if status == 401:
        raise RuntimeError("Wrong web password.")
    image = binary.read_bytes()
    print(f"Uploading {len(image)} bytes...", flush=True)
    status, reply = request(host, "POST", "/api/firmware", image,
                            {HEADER: password, "Content-Type": "application/octet-stream"}, 120)
    if status != 202:
        raise RuntimeError(f"The device rejected the firmware: {reply.get('error', status)}")
    print("Installed. Waiting for the restart...", flush=True)
    time.sleep(4)
    deadline = time.monotonic() + restart_timeout
    while time.monotonic() < deadline:
        try:
            state = request(host, "GET", "/api/status", timeout=5)[1]
        except (OSError, http.client.HTTPException, ValueError):
            time.sleep(2)
            continue
        if state["update"]["state"] != "restarting":
            print(f"{host} is back, running {state['version']}.")
            return
        time.sleep(1)
    raise RuntimeError("The device did not come back. An unreachable image rolls back after 3 minutes.")
