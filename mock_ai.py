#!/usr/bin/env python3
"""Tiny fake of the Anthropic Messages API, used by CI so AI features are tested without a real key or cost."""
import json
import re
import sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer


class Handler(BaseHTTPRequestHandler):
    def _send(self, code, obj):
        data = json.dumps(obj).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_POST(self):
        if not self.headers.get("x-api-key") or not self.headers.get("anthropic-version"):
            return self._send(401, {"type": "error", "error": {"type": "authentication_error", "message": "missing headers"}})
        length = int(self.headers.get("Content-Length", "0"))
        body = json.loads(self.rfile.read(length) or b"{}")
        system = body.get("system", "") or ""
        text = " ".join(m["content"] if isinstance(m.get("content"), str) else json.dumps(m.get("content")) for m in body.get("messages", []))
        roles = [m.get("role") for m in body.get("messages", [])]
        if not roles or roles[0] != "user" or any(a == b for a, b in zip(roles, roles[1:])):
            return self._send(400, {"type": "error", "error": {"type": "invalid_request_error", "message": "roles must alternate"}})
        if "[TASK:GRADE]" in system:
            m = re.search(r"Maximum score: ([0-9.]+)", text)
            mx = float(m.group(1)) if m else 1.0
            if "LOWCONF" in text:
                out = {"score": round(mx / 2, 2), "confidence": 0.3, "feedback": "Needs teacher"}
            else:
                out = {"score": mx, "confidence": 0.9, "feedback": "Mock feedback"}
            reply = json.dumps(out)
        elif "[TASK:RECOMMEND]" in system:
            reply = "- Review recursion basics\n- Practice more examples"
        else:
            reply = "MOCK-REPLY"
        self._send(200, {"id": "msg_mock", "type": "message", "role": "assistant", "model": body.get("model"),
                         "content": [{"type": "text", "text": reply}], "stop_reason": "end_turn"})

    def log_message(self, *args):
        pass


if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 9999
    ThreadingHTTPServer(("127.0.0.1", port), Handler).serve_forever()
