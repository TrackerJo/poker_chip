import base64
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import struct
from tools.klippy_puck import Puck, GAMES, INBOX, OUTBOX, ALERTS, ROOT, sha, save, encoded_tag


class PuckTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.addCleanup(os.chdir, os.getcwd())
        os.chdir(tmp.name)
        self.restart()

    def restart(self):
        self.puck = Puck(lambda: True)
        self.call('hello', owner='test-owner', pair=True)

    def call(self, op, **args):
        return self.puck.handle(dict(op=op, v=1, **args))

    def push(self, kind, key, data, **args):
        spec = dict(id=key, kind=kind, size=len(data), sha=sha(data), **args)
        offset = self.call('begin', **spec)['offset']
        while offset < len(data):
            part = data[offset:offset+3072]
            offset = self.call('write', id=key, offset=offset,
                               data=base64.b64encode(part).decode())['offset']
        return self.call('commit', **spec)

    def test_ownership(self):
        with self.assertRaises(ValueError):
            self.call('hello', owner='different', pair=True)
        with self.assertRaises(ValueError):
            self.call('status')
        self.restart()
        self.call('release')
        self.puck = Puck(lambda: False)
        with self.assertRaises(ValueError):
            self.call('hello', owner='different', pair=True)

    def test_archive_only_retired_after_verified_ack(self):
        path = GAMES/'game-123.json'
        save(path, {'game':{'kind':'cribbage'}})
        first = self.call('status')['games'][0]
        self.restart()
        self.assertEqual(first, self.call('status')['games'][0])
        with self.assertRaises(ValueError):
            self.call('saved', id=first['id'], sha='wrong')
        self.assertTrue(path.exists())
        self.call('saved', **first)
        self.assertFalse(path.exists())

    def test_full_storage_keeps_incoming_note_pending(self):
        self.push('friends', 'contacts', json.dumps({
            'account':'me','friends':[{'id':'friend','name':'Sam'}]}).encode())
        data = struct.pack('<4sI4s4sIHHIIHH4sI', b'RIFF', 320036, b'WAVE', b'fmt ',
                           16,1,1,16000,32000,2,16,b'data',320000) + bytes(320000)
        with patch('tools.klippy_puck.shutil.disk_usage') as usage:
            usage.return_value.free = 0
            with self.assertRaisesRegex(ValueError, 'storage full'):
                self.push('inbox', 'note-full', data, account='me', sender='friend', created=2000)
        self.assertFalse(INBOX.exists())
        self.assertFalse(ALERTS.exists())
        self.restart()
        self.push('inbox', 'note-full', data, account='me', sender='friend', created=2000)
        self.assertEqual((INBOX/'1-2000-note-full.wav').read_bytes(), data)
        self.assertEqual(list(ALERTS.iterdir()), [ALERTS/'note-full'])

    def test_resumed_clip_and_duplicate_alert(self):
        self.push('friends', 'contacts', json.dumps({
            'account':'me','friends':[{'id':'friend','name':'Sam'}]}).encode())
        data = struct.pack('<4sI4s4sIHHIIHH4sI', b'RIFF', 48036, b'WAVE', b'fmt ',
                           16,1,1,16000,32000,2,16,b'data',48000) + bytes(48000)
        spec = dict(kind='inbox', id='note-1', sha=sha(data), size=len(data),
                    account='me', sender='friend', created=1000)
        self.call('begin', **spec)
        self.call('write',id='note-1', offset=0,data=base64.b64encode(data[:200]).decode())
        self.restart()
        self.assertEqual(self.call('begin',**spec)['offset'],200)
        for key in ['note-1','note-1','note-2']:
            self.push('inbox', key, data, account='me',sender='friend',created=1000)
        self.assertEqual(len(list(INBOX.iterdir())),2)
        self.assertEqual(len(list(ALERTS.iterdir())), 2)
        (ALERTS/'note-1').rename(ROOT/'stored-note-1')
        self.restart()
        with self.assertRaisesRegex(ValueError, 'Conflicting voice note ID'):
            self.push('inbox','note-1',data[:-1]+bytes([1]),account='me',sender='friend',created=1000)
        note = INBOX/'1-1000-note-1.wav'
        self.assertEqual(note.read_bytes(), data)
        note.rename(str(note)+'.read')
        self.assertEqual(self.call('status')['played'],['note-1'])
        self.call('received',id='note-1')
        self.push('inbox','note-1',data,account='me',sender='friend',created=1000)
        self.assertEqual(len(list(INBOX.iterdir())),1)
        self.assertEqual(list(ALERTS.iterdir()), [ALERTS/'note-2'])
        draft = OUTBOX/'note-abcdef'
        save(draft/'note.wav',data)
        save(draft/'recipients.txt',b'1\n')
        spec = self.call('status')['outbox'][0]
        self.assertEqual(spec['to'],['friend'])
        os.utime(draft,(10,10))
        self.restart()
        self.assertEqual(self.call('status')['outbox'][0],spec)
        self.call('saved',**spec)
        self.assertFalse(draft.exists())

    def test_tag_requires_complete_readback_on_restart(self):
        path = Path('nfc-tag.json')
        url = 'https://example.com'
        snapshot = dict(id='home', name='Home', data=url, verified=True)
        raw = bytes.fromhex('0310d1010c5504') + b'example.com' + bytes([254])
        self.assertEqual(encoded_tag(url), raw)
        save(path, dict(snapshot, ndef=raw.hex()))
        self.restart()
        self.assertEqual(self.call('status')['tag'], snapshot)
        for invalid in (snapshot, dict(snapshot, ndef=raw[:-1].hex()), b'{'):
            save(path, invalid)
            self.restart()
            state = self.call('status')
            self.assertIsNone(state['tag'])
            self.assertEqual(state['tagError'], 'readback')

    def test_preset_replay_and_byte_budget(self):
        def push(key, revision, url):
            batch = dict(id=key, revision=revision,
                         presets=[dict(id='home',name='Home',data=url)])
            return self.push('presets',key,json.dumps(batch).encode())
        for _ in range(2):
            self.assertEqual(push('new',3,'https://example.com')['applied'],3)
        with self.assertRaises(ValueError):
            push('old',2,'https://other.example')
        with self.assertRaises(ValueError):
            push('large',4,'https://example.com/'+'a'*2025)
        self.restart()
        self.assertEqual(self.call('status')['presetId'],'new')
        self.assertIsNone(self.call('status')['tag'])

    def test_invalid_audio_never_alerts(self):
        self.push('friends','contacts',json.dumps({
            'account':'me','friends':[{'id':'friend','name':'Sam'}]}).encode())
        with self.assertRaises(ValueError):
            self.push('inbox','bad',b'RIFF'+bytes(48000),
                      account='me',sender='friend',created=1000)
        self.assertFalse(INBOX.exists())
