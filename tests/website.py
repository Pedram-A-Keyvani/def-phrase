"""Runs the built website of def-phrase-sample and asks it for what it has, and for what it has not:
python3 tests/website.py APP"""
import os
import socket
import subprocess
import sys
import time
import urllib.error
import urllib.request

PORT = 8765
ASKED = [  # an address, the status, and words of the answer
    ("/", 200, "</html>"),
    ("/hello", 200, "</html>"),
    ("/nowhere", 404, "</html>"),
    ("/api/bmi?weight=70&height=175", 200, '{"bmi": 22.9, "verdict": "healthy"}'),
    ("/api/bmi?weight=abc", 400, "error"),
    ("/api/hello?name=J%C3%A9r%C3%B4me+B", 200, "J\\u00e9r\\u00f4me B"),
    ("/api/none", 404, "There is nothing at /api/none."),
]
opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
failed = 0


def check(name, right, said=""):
    global failed
    failed += not right
    print(("ok      " if right else "FAILED  ") + name, "" if right else repr(said)[:300], flush=True)


def get(address, data=None):
    try:
        with opener.open(f"http://127.0.0.1:{PORT}{address}", data, timeout=10) as answer:
            return answer.status, answer.read().decode()
    except urllib.error.HTTPError as error:
        return error.code, error.read().decode()


def run(port):
    return subprocess.Popen([sys.argv[1]], env={**os.environ, "PORT": str(port)}, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)


server = run(PORT)
try:
    for _ in range(100):
        try:
            socket.create_connection(("127.0.0.1", PORT), 1).close()
            break
        except OSError:
            time.sleep(0.1)
    for address, status, words in ASKED:
        said = get(address)
        check(address, said[0] == status and words in said[1], said)
    check("only GET is answered", get("/", b"x=1")[0] == 405)
    silent = socket.create_connection(("127.0.0.1", PORT))
    began = time.time()
    said = get("/api/visit")
    check("a silent visitor holds the next one 2 seconds at most", said[0] == 200 and time.time() - began < 4, time.time() - began)
    silent.close()
    check("50 pages, one after another", all(get("/")[0] == 200 for _ in range(50)))
    second = run(PORT)  # a port that is taken
    said = second.communicate(timeout=20)[0].decode()
    check("a taken port is said", second.returncode == 1 and "another program is using it" in said, said)
    check("it still runs", server.poll() is None)
finally:
    server.kill()
print(f"the website: {failed} failed")
sys.exit(failed > 0)
