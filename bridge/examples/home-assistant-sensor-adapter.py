#!/usr/bin/env python3
"""Loopback Home Assistant state adapter for the Waveshare AI Sensor contract.

With HOUSE_MODE=input_select.<name> the readings carry that entity's options (the slider of the Sensor page), and
POST with ``X-Waveshare-Mode: <option>`` chooses one of them. Nothing else can be changed through it.
"""

import json
import os
import re
import time
import urllib.error
import urllib.parse
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer


PATH = "/api/waveshare-sensors"
KEYS = ("temperature", "humidity", "pressure", "pm1", "pm25", "pm10")
ENTITY = re.compile(r"[a-z0-9_]+\.[a-z0-9_]+")
SELECT = re.compile(r"input_select\.[a-z0-9_]+")
MAX_UPSTREAM_BYTES = 65536
MAX_STATE_BYTES = 256


class NoRedirectHandler(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, request, file, code, message, headers, new_url):
        return None


OPENER = urllib.request.build_opener(NoRedirectHandler)


def settings():
    base = os.environ.get("HOME_ASSISTANT_URL", "").rstrip("/")
    token = os.environ.get("HOME_ASSISTANT_TOKEN", "")
    entities = {key: os.environ.get(f"SENSOR_{key.upper()}", "") for key in KEYS}
    if not base.startswith("https://") or not token or not all(ENTITY.fullmatch(v) for v in entities.values()):
        raise SystemExit("set HTTPS HOME_ASSISTANT_URL, HOME_ASSISTANT_TOKEN and all six SENSOR_* entity ids")
    mode = os.environ.get("HOUSE_MODE", "")
    if mode and not SELECT.fullmatch(mode):
        raise SystemExit("HOUSE_MODE is the entity id of an input_select, or empty")
    return base, token, entities, mode


BASE, TOKEN, ENTITIES, MODE = settings()


def entity_state(entity_id):
    url = f"{BASE}/api/states/{urllib.parse.quote(entity_id, safe='.') }"
    request = urllib.request.Request(
        url,
        headers={"Authorization": f"Bearer {TOKEN}", "Accept": "application/json"},
    )
    with OPENER.open(request, timeout=5) as response:
        raw_body = response.read(MAX_UPSTREAM_BYTES + 1)
    if len(raw_body) > MAX_UPSTREAM_BYTES:
        raise ValueError("Home Assistant state response exceeds byte limit")
    body = json.loads(raw_body)
    if not isinstance(body, dict):
        raise ValueError("Home Assistant state response must be a JSON object")
    return body


def state(entity_id):
    value = entity_state(entity_id).get("state")
    if not isinstance(value, str):
        return "unavailable"
    if len(value.encode("utf-8")) > MAX_STATE_BYTES:
        raise ValueError("Home Assistant state value exceeds byte limit")
    return value


def house_mode():
    """{"state", "options"} of HOUSE_MODE, or None: not configured, or Home Assistant has no such list now."""
    if not MODE:
        return None
    body = entity_state(MODE)
    attributes = body.get("attributes")
    options = attributes.get("options") if isinstance(attributes, dict) else None
    if not isinstance(options, list) or not all(isinstance(option, str) for option in options):
        return None
    return {"state": str(body.get("state")), "options": options}


def choose_mode(option):
    request = urllib.request.Request(
        f"{BASE}/api/services/input_select/select_option",
        data=json.dumps({"entity_id": MODE, "option": option}).encode(),
        headers={"Authorization": f"Bearer {TOKEN}", "Content-Type": "application/json"},
        method="POST",
    )
    with OPENER.open(request, timeout=5) as response:
        response.read(MAX_UPSTREAM_BYTES)


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path != PATH:
            self.send_error(404)
            return
        try:
            sensors = {key: {"state": state(entity)} for key, entity in ENTITIES.items()}
            try:
                mode = house_mode()
            except (OSError, ValueError, urllib.error.URLError):     # the slider is optional: the readings still go out
                mode = None
            body = {"now": int(time.time()), "sensors": sensors, **({"mode": mode} if mode else {})}
            payload = json.dumps(body, separators=(",", ":")).encode()
        except (OSError, ValueError, urllib.error.URLError, json.JSONDecodeError):
            self.send_error(502, "Home Assistant unavailable")
            return
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(payload)))
        self.end_headers()
        self.wfile.write(payload)

    def do_POST(self):
        if self.path != PATH or not MODE:
            self.send_error(404)
            return
        names = self.headers.get_all("X-Waveshare-Mode", [])
        if len(names) != 1 or self.headers.get("Content-Length", "0") != "0" or self.headers.get("Transfer-Encoding"):
            self.close_connection = True
            self.send_error(400)
            return
        try:
            mode = house_mode()
            if mode is None or names[0] not in mode["options"]:
                self.send_error(400)
                return
            choose_mode(names[0])
        except (OSError, ValueError, urllib.error.URLError, json.JSONDecodeError):
            self.send_error(502, "Home Assistant unavailable")
            return
        self.send_response(204)
        self.end_headers()

    def log_message(self, format, *args):
        return


if __name__ == "__main__":
    ThreadingHTTPServer(("127.0.0.1", 8099), Handler).serve_forever()
