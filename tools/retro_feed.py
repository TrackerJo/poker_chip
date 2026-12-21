"""Prepare Retro photos for the C player. This script never posts to Retro."""

import argparse
import array
from datetime import datetime
import hashlib
import io
import os
from pathlib import Path
import struct
import sys
import tempfile
import time
from urllib.parse import urlsplit

from PIL import Image, ImageDraw, ImageOps

ROOT = Path(__file__).resolve().parents[1]
SIZE = 240


def encode_frame(image, size=SIZE):
    fitted = ImageOps.fit(ImageOps.exif_transpose(image).convert("RGB"),
                         (size, size), method=Image.Resampling.LANCZOS)
    mask = Image.new("L", (size, size))
    ImageDraw.Draw(mask).ellipse((0, 0, size - 1, size - 1), fill=255)
    rounded = Image.new("RGB", (size, size))
    rounded.paste(fitted, (0, 0), mask)
    rgb = rounded.tobytes()
    pixels = array.array("H", (((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
                               for r, g, b in zip(rgb[0::3], rgb[1::3], rgb[2::3])))
    if sys.byteorder != "little":
        pixels.byteswap()
    return struct.pack("<4sHH", b"RPF1", size, size) + pixels.tobytes()


def atomic_write(path, data):
    descriptor, name = tempfile.mkstemp(dir=path.parent, prefix=".frame-")
    try:
        with os.fdopen(descriptor, "wb") as stream:
            stream.write(data)
        os.replace(name, path)
    finally:
        if os.path.exists(name):
            os.unlink(name)


def save_frames(directory, frames):
    directory.mkdir(parents=True, exist_ok=True, mode=0o700)
    manifest = []
    for data, caption in frames:
        name = hashlib.sha256(data).hexdigest() + ".rpf"
        atomic_write(directory / name, data)
        caption = " ".join(caption.split())
        # Keep manifest rows within the C reader's fixed bounds, even for UTF-8.
        caption = caption.encode("utf-8")[:90].decode("utf-8", errors="ignore")
        manifest.append(f"{name}\t{caption}\n")
    if not manifest:
        raise RuntimeError("No photos were exported. Existing feed files were left unchanged.")
    atomic_write(directory / "feed.txt", "".join(manifest).encode("utf-8"))
    print(f"Prepared {len(manifest)} photos in {directory}")


def demo_frames(size=SIZE):
    for background, accent, caption in [
        ("#183b36", "#b9dfba", "Demo 1 / 3"),
        ("#612d20", "#f4ad72", "Demo 2 / 3"),
        ("#223d60", "#a4c8ea", "Demo 3 / 3"),
    ]:
        image = Image.new("RGB", (SIZE, SIZE), background)
        draw = ImageDraw.Draw(image)
        draw.ellipse((35, 35, 205, 205), fill=accent)
        draw.rectangle((0, 145, SIZE, SIZE), fill=background)
        yield encode_frame(image, size), caption


def connect():
    sdk_path = ROOT / "retro-sdk"
    if not sdk_path.is_dir():
        raise RuntimeError("The retro-sdk checkout is required beside tools/ in this project.")
    sys.path.insert(0, str(sdk_path))
    from retro_sdk import Retro
    from run_retro import restore_session
    client = Retro()
    if not restore_session(client):
        raise RuntimeError("No saved Retro session. Sign in with the terminal client first.")
    return client


def retro_frames(client, usernames, limit, size=SIZE):
    import requests
    from run_retro import save_session

    year, week, _ = datetime.now().isocalendar()
    week_id = f"{year}_{week:02d}"
    if usernames:
        profiles = []
        for username in usernames:
            uid = client.get_user_id(username.lstrip("@"))
            if not uid:
                raise RuntimeError(f"Username not found: {username}")
            profiles.append(uid)
    else:
        profiles = [client.get_current_user_id()]
        profiles += [friend["id"] for friend in client.get_friend_statuses()
                     if friend.get("status") == "accepted"]
    candidates = []
    unavailable = 0
    for uid in dict.fromkeys(profiles):
        try:
            user = client.get_user(uid) or {}
            caption = "@" + user.get("username", "friend")
            for media in client.get_week_media(uid, week_id):
                if media.get("fullSizeURL") and not media.get("videoDurationSeconds") and not media.get("videoURL"):
                    candidates.append((float(media.get("createdAt") or 0), media, caption))
        except Exception:
            unavailable += 1
    if unavailable:
        print(f"Skipped {unavailable} profiles whose photos could not be read.")
    candidates.sort(key=lambda entry: entry[0], reverse=True)
    prepared = 0
    for _, media, caption in candidates:
        if prepared >= limit:
            break
        try:
            url = media["fullSizeURL"]
            parsed = urlsplit(url)
            if parsed.scheme != "https" or parsed.hostname != "firebasestorage.googleapis.com":
                continue
            with requests.get(url, timeout=(10, 30), stream=True, allow_redirects=False) as response:
                response.raise_for_status()
                if response.status_code != 200:
                    continue
                content = bytearray()
                for chunk in response.iter_content(65536):
                    content.extend(chunk)
                    if len(content) > 15 * 1024 * 1024:
                        raise ValueError("Image exceeds download limit")
            with Image.open(io.BytesIO(content)) as image:
                if image.width * image.height > 24_000_000:
                    raise ValueError("Image exceeds decode limit")
                frame = encode_frame(image, size)
            prepared += 1
            yield frame, caption
        except Exception as exc:
            # URLs and response bodies may contain private download credentials.
            print(f"Skipped a photo ({type(exc).__name__}).")
    save_session(client)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "retro-feed-data")
    parser.add_argument("--demo", action="store_true", help="Generate three offline sample frames")
    parser.add_argument("--size", type=int, choices=(240, 466), default=240, help="Frame resolution; use 466 for the planned AMOLED")
    parser.add_argument("--username", action="append", help="Limit to this profile; repeat for multiple profiles")
    parser.add_argument("--limit", type=int, default=32, help="Maximum feed size (1–64)")
    parser.add_argument("--watch", type=int, metavar="SECONDS", help="Refresh every N seconds (minimum 60)")
    args = parser.parse_args()
    if not 1 <= args.limit <= 64:
        parser.error("--limit must be 1–64")
    if args.watch is not None and args.watch < 60:
        parser.error("--watch must be at least 60 seconds")
    client = None if args.demo else connect()
    while True:
        try:
            frames = demo_frames(args.size) if args.demo else retro_frames(client, args.username, args.limit, args.size)
            save_frames(args.output, frames)
        except Exception as exc:
            if not args.watch:
                raise
            print(f"Refresh failed ({type(exc).__name__}); retaining the previous feed.")
        if not args.watch:
            return
        time.sleep(args.watch)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nStopped.")
    except Exception as exc:
        print(str(exc) if isinstance(exc, RuntimeError) else f"Export failed ({type(exc).__name__}).", file=sys.stderr)
        sys.exit(1)
