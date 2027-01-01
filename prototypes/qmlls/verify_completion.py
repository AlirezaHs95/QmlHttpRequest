"""Check const constructor completion against a built QMLHttpRequest module."""
import argparse
import json
import os
import queue
import subprocess
import tempfile
import threading
from pathlib import Path


def read_messages(stream, inbox):
    try:
        while True:
            headers = {}
            for line in iter(stream.readline, b""):
                if not line.strip():
                    break
                key, value = line.split(b":", 1)
                headers[key.strip().lower()] = value.strip()
            if b"content-length" not in headers:
                break
            body = stream.read(int(headers[b"content-length"]))
            inbox.put(json.loads(body))
    finally:
        inbox.put(None)


def send(stream, method, params, request_id=None):
    message = {"jsonrpc": "2.0", "method": method, "params": params}
    if request_id is not None:
        message["id"] = request_id
    body = json.dumps(message).encode("utf-8")
    stream.write(f"Content-Length: {len(body)}\r\n\r\n".encode("ascii") + body)
    stream.flush()


def response(inbox, request_id):
    while True:
        message = inbox.get(timeout=20)
        if message is None:
            raise RuntimeError("qmlls closed its output before responding")
        if message.get("id") == request_id:
            if "error" in message:
                raise RuntimeError(message["error"])
            return message["result"]


def complete(server, inbox, folder, name, statements, request_id):
    source = (
        "import QtQml\nimport QMLHttpRequest 1.1\nQtObject {\n"
        "    function probe(typed: QMLHttpRequest) {\n"
        f"        {statements}\n"
        "    }\n}\n"
    )
    path = folder / f"{name}.qml"
    path.write_text(source, encoding="utf-8")
    uri = path.as_uri()
    send(server.stdin, "textDocument/didOpen", {
        "textDocument": {"uri": uri, "languageId": "qml", "version": 1, "text": source}
    })
    lines = source.splitlines()
    row = next(i for i, line in enumerate(lines) if line.endswith("."))
    send(server.stdin, "textDocument/completion", {
        "textDocument": {"uri": uri},
        "position": {"line": row, "character": len(lines[row])},
        "context": {"triggerKind": 2, "triggerCharacter": "."},
    }, request_id)
    result = response(inbox, request_id)
    items = result["items"] if isinstance(result, dict) else result
    send(server.stdin, "textDocument/didClose", {"textDocument": {"uri": uri}})
    return {item["label"] for item in items}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("server", type=Path)
    parser.add_argument("import_root", type=Path, help="directory containing QMLHttpRequest/qmldir")
    parser.add_argument("--baseline", action="store_true", help="expect stock Qt 6.11.1 behavior")
    args = parser.parse_args()
    members = {"send", "abort", "onFinished", "downloading", "statusCode", "responseText"}
    cases = {
        "Typed": "typed.",
        "Const": "const request = new QMLHttpRequest(); request.",
        "Options": "const request = new QMLHttpRequest({timeout: 1234}); request.",
        "Captured": "const request = new QMLHttpRequest();\n        return () => {\n            request.\n        }",
        "Shadowed": "function QMLHttpRequest() {}\n        const request = new QMLHttpRequest(); request.",
        "Mutable": "let request = new QMLHttpRequest(); request = {}; request.",
    }
    command = [str(args.server.resolve()), "--ignore-settings", "--no-cmake-calls",
               "-I", str(args.import_root.resolve())]
    with tempfile.TemporaryDirectory() as directory, subprocess.Popen(
        command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL
    ) as server:
        try:
            folder = Path(directory).resolve()
            inbox = queue.Queue()
            threading.Thread(target=read_messages, args=(server.stdout, inbox), daemon=True).start()
            send(server.stdin, "initialize", {
                "processId": os.getpid(), "rootUri": folder.as_uri(), "capabilities": {}
            }, 1)
            response(inbox, 1)
            send(server.stdin, "initialized", {})
            results = {}
            for request_id, (name, statements) in enumerate(cases.items(), start=2):
                labels = complete(server, inbox, folder, name, statements, request_id)
                results[name] = labels
                print(f"{name:10} {len(labels):3} labels   {', '.join(sorted(labels & members))}")
            if not members <= results["Typed"]:
                raise SystemExit("Typed control failed. Check the module and Qt kit import paths.")
            for name in ("Const", "Options", "Captured"):
                expected = set() if args.baseline else results["Typed"]
                if results[name] != expected:
                    raise SystemExit(f"{name} differs from the expected label set")
            for name in ("Shadowed", "Mutable"):
                if results[name] & members:
                    raise SystemExit(f"{name} incorrectly inferred QMLHttpRequest")
        finally:
            server.kill()


if __name__ == "__main__":
    main()
