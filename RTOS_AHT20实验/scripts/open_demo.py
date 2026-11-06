"""打开电脑演示。--serve由启动器放到隐藏子进程，仅监听本机。"""
from pathlib import Path
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import argparse
import functools
import json
import os
import subprocess
import sys
import time
import urllib.request
import webbrowser

ROOT = Path(__file__).resolve().parents[1]
DEMO = ROOT / '电脑演示'
STATE = ROOT / '过程记录' / '电脑演示服务.json'
SERVICE_ID = 'rtos-aht20-desktop-demo'


class Handler(SimpleHTTPRequestHandler):
    def do_GET(self):
        if self.path == '/__lab_health':
            body = json.dumps({'service': SERVICE_ID}).encode('utf-8')
            self.send_response(200)
            self.send_header('Content-Type', 'application/json')
            self.send_header('Content-Length', str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        super().do_GET()

    def log_message(self, format, *args):
        pass


def existing_url():
    try:
        info = json.loads(STATE.read_text(encoding='utf-8'))
        url = 'http://127.0.0.1:' + str(int(info['port']))
        with urllib.request.urlopen(url + '/__lab_health', timeout=.6) as response:
            if json.load(response).get('service') == SERVICE_ID:
                return url + '/'
    except (OSError, ValueError, KeyError):
        return None


def serve():
    handler = functools.partial(Handler, directory=str(DEMO))
    server = ThreadingHTTPServer(('127.0.0.1', 0), handler)
    STATE.parent.mkdir(exist_ok=True)
    STATE.write_text(json.dumps({'port': server.server_port, 'pid': os.getpid(),
                                'service': SERVICE_ID}), encoding='utf-8')
    try:
        server.serve_forever()
    finally:
        server.server_close()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--serve', action='store_true')
    args = parser.parse_args()
    if args.serve:
        serve()
        return
    url = existing_url()
    if not url:
        options = {'cwd': str(ROOT), 'stdin': subprocess.DEVNULL,
                   'stdout': subprocess.DEVNULL, 'stderr': subprocess.DEVNULL}
        if os.name == 'nt':
            options['creationflags'] = subprocess.CREATE_NO_WINDOW
        subprocess.Popen([sys.executable, str(Path(__file__).resolve()), '--serve'], **options)
        for _ in range(30):
            time.sleep(.1)
            url = existing_url()
            if url:
                break
    if not url:
        raise RuntimeError('电脑演示服务没有启动，请直接打开“电脑演示/index.html”。')
    print(url)
    webbrowser.open(url)


if __name__ == '__main__':
    main()
