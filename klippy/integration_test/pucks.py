"""Launch two local Klippy peripherals and run the native Flutter mailbox test."""
import io
import json
import os
from pathlib import Path
import socketserver
import subprocess
import sys
import tempfile
import wave
from multiprocessing import Process

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1]))
from tools.klippy_puck import Puck, ROOT, OUTBOX, INBOX, ALERTS, load, save


def peripheral(directory, port):
    os.chdir(directory)
    audio = io.BytesIO()
    with wave.open(audio, 'wb') as clip:
        clip.setparams((1, 2, 16000, 0, 'NONE', ''))
        clip.writeframes(bytes(32000))

    class Handler(socketserver.StreamRequestHandler):
        def handle(self):
            puck = Puck(lambda: True)
            while raw := self.rfile.readline(16385):
                request = json.loads(raw)
                response = puck.respond(raw)
                if request['op'] == 'commit' and request.get('kind') == 'friends':
                    mapping = load(ROOT/'friends')
                    if mapping['numbers'] and not Path('recorded').exists():
                        target = next(iter(mapping['numbers'].values()))
                        save(OUTBOX/'note-sample'/'note.wav', audio.getvalue())
                        save(OUTBOX/'note-sample'/'recipients.txt', f'{target}\n'.encode())
                        Path('recorded').touch()
                if request['op'] == 'commit' and request.get('kind') == 'inbox':
                    for path in INBOX.glob('*.wav'):
                        assert path.read_bytes() == audio.getvalue()
                        subprocess.run([HERE.parents[1]/'build'/'voice_test', 'delivery'],
                                       check=True, timeout=16)
                        assert Path(str(path)+'.read').exists()
                        with Path('alerts').open('a') as log:
                            print('received',file=log)
                self.wfile.write(response)

    socketserver.TCPServer.allow_reuse_address = True
    with socketserver.TCPServer(('127.0.0.1', port), Handler) as server:
        server.serve_forever()


if __name__ == '__main__':
    device, host = sys.argv[1:]
    if host not in ('127.0.0.1', '10.0.2.2'):
        raise ValueError('Use a local emulator.')
    with tempfile.TemporaryDirectory() as tmp:
        processes = []
        try:
            for port in (18754, 18755):
                folder = Path(tmp)/str(port)
                folder.mkdir()
                process = Process(target=peripheral, args=(folder,port))
                process.start()
                processes.append(process)
            subprocess.run(['flutter','test','integration_test/mailbox_test.dart',
                            '-d',device,'--dart-define=EMULATOR_HOST='+host,
                            '--reporter=expanded'],cwd=HERE.parent,check=True)
            for folder in Path(tmp).iterdir():
                assert (folder/'alerts').read_text() == 'received\n'
                assert not list((folder/OUTBOX).glob('note-*'))
                assert not list((folder/INBOX).glob('*.read'))
                assert not list((folder/ALERTS).iterdir())
                assert len(list((folder/ROOT).glob('stored-*'))) == 1
        finally:
            for process in processes:
                process.terminate()
                process.join()
