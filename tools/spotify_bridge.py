#!/usr/bin/env python3
"""Local Spotify Web API bridge for the Poker Chip simulator."""

import argparse
import base64
import hashlib
from http.server import BaseHTTPRequestHandler, HTTPServer
import json
import os
import re
import secrets
import time
from urllib.error import HTTPError, URLError
from urllib.parse import parse_qs, urlencode, urlsplit
from urllib.request import Request, urlopen


HOST = "127.0.0.1"
PORT = 8765
ORIGIN = f"http://{HOST}:{PORT}"
REDIRECT_URI = f"{ORIGIN}/callback"
ACCOUNTS = "https://accounts.spotify.com"
API = "https://api.spotify.com/v1"
SCOPES = "user-read-playback-state user-modify-playback-state playlist-read-private"
SPOTIFY_ID = r"[A-Za-z0-9]{22}"
COMMANDS = {
    "play": ("PUT", "/me/player/play", "resuming"),
    "pause": ("PUT", "/me/player/pause", "pausing"),
    "next": ("POST", "/me/player/next", "skipping_next"),
    "previous": ("POST", "/me/player/previous", "skipping_prev"),
}


def display_text(value):
    """Fit a UTF-8 string into a 128-byte C buffer including its terminator."""
    return value.replace("\0", " ").encode("utf-8")[:127].decode("utf-8", "ignore")


class BridgeError(Exception):
    def __init__(self, status, message, retry_after=None):
        super().__init__(message)
        self.status = status
        self.retry_after = retry_after


def request_json(url, method="GET", headers=None, data=None):
    request = Request(url, data=data, headers=headers or {}, method=method)
    try:
        with urlopen(request, timeout=5) as response:
            return json.load(response) if response.status != 204 else None
    except HTTPError as error:
        with error:
            try:
                payload = json.load(error)
            except ValueError:
                payload = {}
            details = payload.get("error")
            if isinstance(details, dict):
                message = details.get("message") or f"Spotify returned HTTP {error.code}."
            else:
                message = payload.get("error_description") or details or f"Spotify returned HTTP {error.code}."
            raise BridgeError(error.code, message, error.headers.get("Retry-After")) from error
    except (URLError, TimeoutError, ValueError) as error:
        raise BridgeError(502, "Could not read a response from Spotify.") from error


class Spotify:
    def __init__(self, client_id):
        self.client_id = client_id
        self.login = None
        self.token = None
        self.expires_at = 0
        self.retry_at = 0

    def login_url(self):
        state = secrets.token_urlsafe(32)
        verifier = secrets.token_urlsafe(64)
        digest = hashlib.sha256(verifier.encode("ascii")).digest()
        challenge = base64.urlsafe_b64encode(digest).decode("ascii").rstrip("=")
        self.login = (state, verifier, time.monotonic() + 600)
        query = urlencode({
            "client_id": self.client_id,
            "response_type": "code",
            "redirect_uri": REDIRECT_URI,
            "scope": SCOPES,
            "state": state,
            "code_challenge_method": "S256",
            "code_challenge": challenge,
        })
        return f"{ACCOUNTS}/authorize?{query}"

    def finish_login(self, query):
        state = query.get("state", [""])[0]
        if (self.login is None or time.monotonic() > self.login[2]
                or not secrets.compare_digest(state.encode(), self.login[0].encode())):
            raise BridgeError(400, f"Invalid or expired sign-in. Open {ORIGIN}/login to try again.")
        _, verifier, _ = self.login
        self.login = None
        code = query.get("code", [None])[0]
        if code is None:
            raise BridgeError(401, "Spotify sign-in was canceled or denied.")
        self.exchange_token({
            "grant_type": "authorization_code",
            "redirect_uri": REDIRECT_URI,
            "code": code,
            "code_verifier": verifier,
        })

    def exchange_token(self, fields):
        data = urlencode({"client_id": self.client_id, **fields}).encode("ascii")
        token = request_json(f"{ACCOUNTS}/api/token", "POST", {
            "Content-Type": "application/x-www-form-urlencoded",
        }, data)
        if not isinstance(token, dict) or not token.get("access_token"):
            raise BridgeError(502, "Spotify did not return an access token.")
        if self.token and fields["grant_type"] == "refresh_token":
            token.setdefault("refresh_token", self.token.get("refresh_token"))
        self.token = token
        self.expires_at = time.monotonic() + max(0, token.get("expires_in", 3600) - 30)

    def access_token(self, force_refresh=False):
        if self.token and (force_refresh or time.monotonic() >= self.expires_at):
            refresh_token = self.token.get("refresh_token")
            if refresh_token:
                try:
                    self.exchange_token({"grant_type": "refresh_token", "refresh_token": refresh_token})
                except BridgeError as error:
                    if error.status not in (400, 401):
                        raise
                    self.token = None
            else:
                self.token = None
        if not self.token:
            raise BridgeError(401, f"Sign in at {ORIGIN}/login.")
        return self.token["access_token"]

    def api(self, path, method="GET", query=None, body=None):
        remaining = self.retry_at - time.monotonic()
        if remaining > 0:
            raise BridgeError(429, "Spotify rate limit reached.", str(int(remaining) + 1))
        url = API + path
        if query:
            url += "?" + urlencode(query)
        data = json.dumps(body).encode() if body is not None else None
        headers = {"Content-Type": "application/json"} if data is not None else {}
        try:
            headers["Authorization"] = f"Bearer {self.access_token()}"
            try:
                return request_json(url, method, headers, data)
            except BridgeError as error:
                if error.status != 401:
                    raise
                headers["Authorization"] = f"Bearer {self.access_token(force_refresh=True)}"
                return request_json(url, method, headers, data)
        except BridgeError as error:
            if error.status == 429:
                delay = error.retry_after or "1"
                self.retry_at = time.monotonic() + (int(delay) if delay.isdecimal() else 1)
            raise

    def playlists(self, query):
        page = self.api("/me/playlists", query=query)
        if not isinstance(page, dict) or not isinstance(page.get("items"), list):
            raise BridgeError(502, "Invalid playlist page from Spotify.")

        items = []
        for entry in page["items"]:
            if not isinstance(entry, dict):
                continue
            uri = entry.get("uri")
            if not isinstance(uri, str) or not re.fullmatch(f"spotify:playlist:{SPOTIFY_ID}", uri):
                continue
            name = entry.get("name")
            if not isinstance(name, str) or not name:
                name = "Untitled playlist"
            items.append({"name": display_text(name), "uri": uri})

        # Advance past skipped entries too.
        next_offset = query["offset"] + query["limit"] if page.get("next") else None
        return {"items": items, "nextOffset": next_offset}

    def playlist_tracks(self, path, query):
        page = self.api(path, query={**query, "additional_types": "track,episode"})
        if not isinstance(page, dict) or not isinstance(page.get("items"), list):
            raise BridgeError(502, "Invalid playlist items from Spotify.")

        items = []
        # Spotify playback offsets include entries that the chip skips.
        for position, entry in enumerate(page["items"], start=query["offset"]):
            if not isinstance(entry, dict):
                continue
            item = entry.get("item") or entry.get("track")
            if not isinstance(item, dict) or item.get("type", "track") not in ("track", "episode"):
                continue
            if item.get("is_playable") is False or entry.get("is_local") or item.get("is_local"):
                continue
            title = item.get("name")
            if not isinstance(title, str) or not title:
                continue
            if item.get("type") == "episode":
                show = item.get("show")
                show = show if isinstance(show, dict) else {}
                artist = next((name for name in (show.get("name"), show.get("publisher"))
                               if isinstance(name, str) and name), "Podcast")
            else:
                artists = item.get("artists")
                names = []
                if isinstance(artists, list):
                    for artist in artists:
                        if isinstance(artist, dict) and isinstance(artist.get("name"), str) and artist["name"]:
                            names.append(artist["name"])
                artist = ", ".join(names) or "Unknown artist"
            items.append({
                "title": display_text(title),
                "artist": display_text(artist),
                "position": position,
            })

        next_offset = query["offset"] + query["limit"] if page.get("next") else None
        return {"items": items, "nextOffset": next_offset}

    def playback(self):
        if not self.token:
            return {"status": "signed_out"}
        try:
            state = self.api("/me/player") or {}
        except BridgeError as error:
            if error.status == 401 and not self.token:
                return {"status": "signed_out"}
            raise
        item = state.get("item")
        device = state.get("device") or {}
        if not item:
            return {"status": "no_track", "device": device or None}
        album = item.get("album") or {}
        show = item.get("show") or {}
        actions = state.get("actions") or {}
        disallows = actions.get("disallows", actions)
        return {
            "status": "ready",
            "device": device,
            "player": {
                "name": "Spotify",
                "state": "playing" if state.get("is_playing") else "paused",
                "elapsedSeconds": (state.get("progress_ms") or 0) / 1000,
            },
            "track": {
                "title": item.get("name"),
                "artist": ", ".join(a["name"] for a in item.get("artists") or []) or show.get("publisher"),
                "album": album.get("name") or show.get("name"),
                "durationSeconds": (item.get("duration_ms") or 0) / 1000,
                "url": (item.get("external_urls") or {}).get("spotify"),
            },
            "queue": {
                "shuffleMode": "all" if state.get("shuffle_state") else "off",
                "repeatMode": {"track": "one", "context": "all", "off": "off"}.get(state.get("repeat_state")),
            },
            "supportedCommands": [
                name for name, (_, _, action) in COMMANDS.items()
                if not device.get("is_restricted") and not disallows.get(action)
            ],
        }

    def command(self, request):
        command = request.get("command")
        device_id = request.get("deviceId")
        if device_id is not None and (not isinstance(device_id, str) or not device_id):
            raise BridgeError(400, "deviceId must be a nonempty string.")
        query = {"device_id": device_id} if device_id else None
        if isinstance(command, str) and command in COMMANDS:
            method, path, _ = COMMANDS[command]
            self.api(path, method, query)
        elif command == "play_playlist_track":
            uri = request.get("playlistUri")
            position = request.get("position", 0)
            if (not isinstance(uri, str) or not re.fullmatch(f"spotify:playlist:{SPOTIFY_ID}", uri)
                    or type(position) is not int or position < 0):
                raise BridgeError(400, "Provide a Spotify playlistUri and a nonnegative position.")
            self.api("/me/player/play", "PUT", query, {
                "context_uri": uri,
                "offset": {"position": position},
            })
        else:
            raise BridgeError(400, "Unknown playback command.")


class Handler(BaseHTTPRequestHandler):
    def respond(self, status, payload, content_type="application/json", **headers):
        if content_type == "application/json":
            payload = json.dumps(payload, ensure_ascii=False)
        data = payload.encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", f"{content_type}; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("Referrer-Policy", "no-referrer")
        for key, value in headers.items():
            self.send_header(key.replace("_", "-"), value)
        self.end_headers()
        self.wfile.write(data)

    def handle_route(self, route):
        try:
            if (self.headers.get("Host") != f"{HOST}:{PORT}"
                    or self.headers.get("Origin") not in (None, ORIGIN)):
                raise BridgeError(403, "Use the bridge on 127.0.0.1.")
            route(urlsplit(self.path))
        except BridgeError as error:
            headers = {"Retry_After": error.retry_after} if error.retry_after else {}
            self.respond(error.status, {"error": str(error)}, **headers)

    def do_GET(self):
        self.handle_route(self.get_route)

    def get_route(self, url):
        spotify = self.server.spotify
        query = parse_qs(url.query)
        if url.path == "/":
            self.respond(200, f"Poker Chip Spotify bridge\nSign in at {ORIGIN}/login\n", "text/plain")
        elif url.path == "/login":
            self.respond(302, "", "text/plain", Location=spotify.login_url())
        elif url.path == "/callback":
            spotify.finish_login(query)
            self.respond(200, "Connected to Spotify. You can close this tab.", "text/plain")
        elif url.path == "/state":
            self.respond(200, spotify.playback())
        elif url.path == "/playlists":
            self.respond(200, spotify.playlists(self.page_query(query)))
        elif re.fullmatch(f"/playlists/{SPOTIFY_ID}/items", url.path):
            self.respond(200, spotify.playlist_tracks(url.path, self.page_query(query)))
        else:
            raise BridgeError(404, "Unknown bridge endpoint.")

    @staticmethod
    def page_query(query):
        try:
            limit = int(query.get("limit", ["10"])[0])
            offset = int(query.get("offset", ["0"])[0])
        except ValueError as error:
            raise BridgeError(400, "limit and offset must be integers.") from error
        if not 1 <= limit <= 50 or offset < 0:
            raise BridgeError(400, "Use a limit from 1 to 50 and a nonnegative offset.")
        return {"limit": limit, "offset": offset}

    def do_POST(self):
        self.handle_route(self.post_route)

    def post_route(self, url):
        if url.path != "/commands":
            raise BridgeError(404, "Unknown bridge endpoint.")
        if self.headers.get_content_type() != "application/json":
            raise BridgeError(415, "Use Content-Type: application/json.")
        try:
            length = int(self.headers.get("Content-Length", 0))
            if not 1 <= length <= 4096:
                raise ValueError
            request = json.loads(self.rfile.read(length))
        except ValueError as error:
            raise BridgeError(400, "Send a JSON command object up to 4096 bytes.") from error
        if not isinstance(request, dict):
            raise BridgeError(400, "Send a JSON command object.")
        self.server.spotify.command(request)
        self.respond(200, {"ok": True})

    def log_message(self, *_args):
        # OAuth callbacks include a one-time code in the URL.
        pass


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--client-id", default=os.getenv("SPOTIFY_CLIENT_ID"),
                        help="Spotify app Client ID. Defaults to SPOTIFY_CLIENT_ID.")
    args = parser.parse_args()
    if not args.client_id:
        parser.error("set SPOTIFY_CLIENT_ID or pass --client-id")
    try:
        with HTTPServer((HOST, PORT), Handler) as server:
            server.spotify = Spotify(args.client_id)
            print(f"Spotify bridge listening at {ORIGIN}", flush=True)
            print(f"Open {ORIGIN}/login to sign in.", flush=True)
            try:
                server.serve_forever()
            except KeyboardInterrupt:
                pass
    except OSError as error:
        parser.exit(1, f"Could not start the bridge on {HOST}:{PORT}: {error}\n")


if __name__ == "__main__":
    main()
