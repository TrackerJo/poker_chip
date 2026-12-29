"""Klippy V1 peripheral for the LVGL simulator. Run in its data directory."""
import argparse
import base64
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import socketserver
import sys
import time
import uuid
import struct
from urllib.parse import urlsplit

ROOT = Path('.klippy-puck')
PRESETS = Path('nfc-presets.json')
GAMES = Path('finished-games')
INBOX = Path('voice-notes/inbox')
ALERTS = ROOT/'alerts'
OUTBOX = Path('voice-notes/outbox')


def load(path, fallback=None):
    return json.loads(path.read_bytes()) if path.exists() else fallback


def save(path, data):
    path.parent.mkdir(exist_ok=True, parents=True)
    temp = path.with_suffix(path.suffix + '.part')
    with temp.open('wb') as out:
        out.write(data if isinstance(data, bytes) else json.dumps(data).encode())
        out.flush()
        os.fsync(out.fileno())
    temp.replace(path)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def check(ok, reason='Invalid transfer. Retry sync.'):
    if not ok:
        raise ValueError(reason)


def valid(key):
    check(isinstance(key, str) and re.fullmatch('[A-Za-z0-9_-]{1,128}', key))
    return key


def valid_audio(data):
    # Same canonical WAV layout used by the SDL recorder, Flutter and the mailbox.
    return (44 < len(data) <= 320044 and len(data) % 2 == 0 and
            struct.unpack_from('<4sI4s4sIHHIIHH4sI', data) ==
            (b'RIFF', len(data)-8, b'WAVE', b'fmt ', 16, 1, 1, 16000,
             32000, 2, 16, b'data', len(data)-44))


def encoded_tag(url):
    payload = b'\x04' + url[8:].encode()
    header = (struct.pack('>BBB', 0xd1, 1, len(payload)) if len(payload) <= 255
              else struct.pack('>BBI', 0xc1, 1, len(payload)))
    record = header + b'U' + payload
    check(len(record) <= 2048, 'Link too large for tag.')
    length = bytes([len(record)]) if len(record) < 255 else struct.pack('>BH', 255, len(record))
    return b'\x03' + length + record + b'\xfe'


def read_tag():
    path = Path('nfc-tag.json')
    if not path.exists():
        return None, None
    try:
        snapshot = load(path)
        validate_preset(snapshot)
        check(snapshot.pop('ndef') == encoded_tag(snapshot['data']).hex())
        return dict(snapshot, verified=True), None
    except (KeyError, ValueError, TypeError, OSError, AttributeError):
        return None, 'readback'


def validate_preset(preset):
    valid(preset['id'])
    url = preset['data']
    parsed = urlsplit(url)
    check(url.startswith('https://') and parsed.hostname and parsed.username is None
          and not re.search(r'[\s\\\x00-\x1f]', url) and 0 < len(preset['name'].encode()) <= 127)
    check(len(encoded_tag(url)) <= 2048, 'Link too large for tag.')


def manifest():
    for path in sorted(GAMES.glob('game-*.json'))[:8]:
        data = json.dumps(load(path)['game'], separators=(',', ':')).encode()
        yield 'games', path, data, dict(id=valid(path.stem), size=len(data), sha=sha(data))
    mapping = load(ROOT/'friends', {})
    if not mapping.get('account'):
        return
    ids = {str(n): uid for uid, n in mapping['numbers'].items()}
    count = 0
    for path in sorted(OUTBOX.glob('note-*')):
        meta = path/'destination.json'
        if not meta.exists():
            numbers = (path/'recipients.txt').read_text().splitlines()
            if not all(n in ids for n in numbers):
                continue
            save(meta, dict(account=mapping['account'], to=[ids[n] for n in numbers],
                            id=uuid.uuid4().hex))
        destination = load(meta)
        if destination['account'] != mapping['account']:
            continue
        data = (path/'note.wav').read_bytes()
        if 'id' not in destination:
            # Retain the original identifier for pre-upgrade drafts.
            destination['id'] = sha((path.name + str(path.stat().st_mtime_ns)).encode()+data)
            save(meta, destination)
        yield 'outbox', path, data, dict(size=len(data), sha=sha(data), **destination)
        count += 1
        if count == 4:
            break


class Puck:
    def __init__(self, approve):
        ROOT.mkdir(mode=0o700, exist_ok=True)
        self.approve = approve
        self.connected = False
        self.pending = {}

    def status(self):
        (ROOT/'heartbeat').touch()
        presets = load(PRESETS, {})
        friends = load(ROOT/'friends', {})
        tag, error = read_tag()
        if not error and Path('nfc-tag.json.failed').exists():
            error = 'write'
        report = dict(battery=82, charging=False, firmware='Simulator 1.0',
                      features=['games', 'nfc', 'voice', 'music'], maxPresets=10,
                      tagBytes=2048, applied=presets.get('revision', 0), presetId=presets.get('id'),
                      tag=tag, friendId=friends.get('id'), games=[], outbox=[],
                      tagError=error,
                      commands=[], played=[])
        self.pending.clear()
        for kind, path, data, spec in manifest():
            # Reserve space for control commands, played receipts and framing.
            if kind == 'outbox' and len(json.dumps(report)) + len(json.dumps(spec)) > 13000:
                break
            report[kind].append(spec)
            self.pending[spec['id']] = (path, data)
        numbers = set(friends.get('numbers', {}).values())
        for path in sorted(INBOX.glob('*.wav.read')):
            if path.name.split('-')[0].isdigit() and int(path.name.split('-')[0]) in numbers:
                report['played'].append(path.name.split('-', 2)[-1][:-9])
                if len(report['played']) == 12:
                    break
        for path in sorted(ROOT.glob('cmd-*.json'))[:4]:
            command = load(path)
            if command.get('created', 0) < time.time()-45:
                path.unlink(missing_ok=True)
            else:
                report['commands'].append(command)
        return report

    def handle(self, request):
        check(request['v'] == 1, 'Update puck firmware.')
        op = request['op']
        if op == 'hello':
            self.connected = False
            owner = valid(request['owner'])
            stored = load(ROOT/'owner')
            if stored is None:
                check(request.get('pair') and self.approve(), 'Approve pairing on the puck.')
                save(ROOT/'owner', owner)
            else:
                check(stored == owner, 'Already paired. Release the old phone first.')
            self.connected = True
            return dict(protocol=1, confirmed=True, **self.status())
        check(self.connected, 'Pair this phone first.')
        if op == 'status':
            return self.status()
        if op == 'release':
            for filename in ('player', 'command-state', 'heartbeat'):
                (ROOT/filename).unlink(missing_ok=True)
            (ROOT/'owner').unlink()
            self.connected = False
            return {}
        if op == 'rename':
            save(ROOT/'name', request['name'])
            return {}
        if op == 'player':
            save(ROOT/'player', dict(player=request.get('player'), error=request.get('error')))
            return {}
        key = valid(request['id'])
        if op in ('read','saved'):
            path, data = self.pending[key]
            if op == 'read':
                i = request['offset']
                check(0 <= i < len(data))
                return dict(offset=i, data=base64.b64encode(data[i:i+min(3072,request['limit'])]).decode())
            check(request['sha'] == sha(data))
            if path.is_dir():
                shutil.rmtree(path)
            else:
                path.unlink(missing_ok=True)
            del self.pending[key]
            return {}
        if op in ('pending','result'):
            cmd = ROOT/('cmd-'+key+'.json')
            control = load(cmd, {}).get('command') != 'browse'
            if op == 'pending':
                if control:
                    save(ROOT/'command-state', {'id':key, 'status':'pending'})
            if op == 'result':
                if control:
                    save(ROOT/'command-state', {'id':key, 'status':'failed' if request['result'].get('error') else 'success',
                                                'error':request['result'].get('error')})
                save(ROOT/('result-'+key), request['result'])
                cmd.unlink(missing_ok=True)
            return {}
        if op == 'received':
            for path in INBOX.glob('*-*-'+key+'.wav.read'):
                path.unlink()
            return {}
        temp = ROOT/('transfer-'+key)
        spec = ROOT/('start-'+key)
        if op == 'begin':
            check(0 < request['size'] <= 320044)
            if not temp.exists() or load(spec, {}).get('sha') != request['sha']:
                check(shutil.disk_usage(ROOT).free > request['size']*2, 'Puck storage full.')
                save(temp, b'')
                save(spec, request)
            return dict(offset=temp.stat().st_size)
        start = load(spec)
        if op == 'write':
            data = base64.b64decode(request['data'],validate=True)
            offset = temp.stat().st_size
            check(offset == request['offset'] and 0 < len(data) <= 3072 and offset+len(data) <= start['size'])
            with temp.open('ab') as out:
                out.write(data)
                out.flush()
                os.fsync(out.fileno())
            return dict(offset=offset+len(data))
        check(op == 'commit' and start['kind'] == request['kind'])
        data = temp.read_bytes()
        if sha(data) != start['sha'] or len(data) != start['size']:
            temp.unlink()
            raise ValueError('Checksum failed. Retry sync.')
        result = dict(sha=sha(data))
        if start['kind'] == 'presets':
            batch = json.loads(data)
            old = load(PRESETS, {})
            check(batch['id'] == key and len(batch['presets']) <= 10 and
                  len({p['id'] for p in batch['presets']}) == len(batch['presets']))
            check(batch['revision'] > old.get('revision', 0) or old.get('id') == key,
                  'Preset revision is stale. Sync your current list.')
            for preset in batch['presets']:
                validate_preset(preset)
            save(PRESETS, dict(schemaVersion=1, **batch))
            result['applied'] = batch['revision']
        elif start['kind'] == 'friends':
            batch = json.loads(data)
            old = load(ROOT/'friends', {})
            # Never reuse a numeric simulator ID across mailbox accounts.
            identities = old.get('identities', {})
            numbers = {}
            lines = []
            for friend in batch['friends']:
                pair = valid(batch['account']) + ':' + valid(friend['id'])
                num = identities.setdefault(pair, len(identities)+1)
                numbers[friend['id']] = num
                lines.append(str(num)+' '+friend['name'].replace('\n',' ')+'\n')
            save(Path('friends.txt'),''.join(lines).encode())
            save(ROOT/'friends',dict(id=key, numbers=numbers,account=batch['account'],identities=identities))
        elif start['kind'] == 'inbox':
            mapping = load(ROOT/'friends')
            check(start['account']==mapping['account'] and valid_audio(data))
            num = mapping['numbers'][start['sender']]
            path = INBOX/f"{num}-{int(start['created'])}-{key}.wav"
            # The UI claims this file by atomic rename. Check the pending
            # location first so a simultaneous claim cannot cause a replay.
            pending, stored = ALERTS/key, ROOT/('stored-'+key)
            receipt = (path.name+'\n'+sha(data)+'\n').encode()
            try:
                previous = pending.read_bytes()
            except FileNotFoundError:
                previous = stored.read_bytes() if stored.exists() else None
            if previous is None:
                if not Path(str(path)+'.read').exists():
                    save(path, data)
                save(pending, receipt)
            else:
                # Original simulator versions used a boolean tombstone.
                check(previous in (b'true', receipt), 'Conflicting voice note ID.')
        else:
            raise ValueError('Unsupported transfer.')
        temp.unlink()
        spec.unlink()
        return result

    def respond(self, raw):
        message = {}
        try:
            parsed = json.loads(raw)
            check(isinstance(parsed, dict))
            message = parsed
            result = self.handle(message)
        except ValueError as e:
            result = {'error':str(e) if type(e) is ValueError else 'Invalid data.'}
        except (KeyError, TypeError, OSError, AttributeError):
            result = {'error':'Check puck storage and retry.'}
        return json.dumps(dict(v=1,seq=message.get('seq'),**result),separators=(',',':')).encode()+b'\n'


class Session(socketserver.StreamRequestHandler):
    def handle(self):
        puck = Puck(lambda: args.approve or input('Accept this simulator phone? [y/N] ') == 'y')
        while raw := self.rfile.readline(16385):
            if len(raw)>16384:
                return
            self.wfile.write(puck.respond(raw))


if __name__ == '__main__':
    os.umask(0o077)
    if directory := os.getenv('KLIPPY_DATA_DIR'):
        os.chdir(directory)
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", type=int, default=8754, help="local simulator port, 0 for automatic")
    parser.add_argument('--approve',action='store_true',help='auto-confirm local fixture pairing')
    parser.add_argument('--stdio',action='store_true',help='use the Mac BLE adapter')
    args = parser.parse_args()
    if args.stdio:
        def approve():
            print('Type yes on the Mac to pair this phone.',file=sys.stderr)
            with open('/dev/tty') as tty:
                return tty.readline().strip() == 'yes'
        puck = Puck(approve)
        for raw in sys.stdin.buffer:
            if raw==b'disconnect\n':
                puck.connected=False
                continue
            sys.stdout.buffer.write(puck.respond(raw))
            sys.stdout.buffer.flush()
    else:
        socketserver.TCPServer.allow_reuse_address=True
        with socketserver.TCPServer(('127.0.0.1',args.port),Session) as server:
            print(f"Listening on {server.server_address[1]}", flush=True)
            server.serve_forever()
