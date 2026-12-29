from http.server import HTTPServer, BaseHTTPRequestHandler
import json

class Handler(BaseHTTPRequestHandler):

    def respond(self, data):
        body = json.dumps(data).encode()

        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path != "/status":
            self.send_error(404)
            return
        self.respond({
            "temperature": 25,
            "status": "online"
        })

    def do_POST(self):
        length = int(self.headers["Content-Length"])
        data = json.loads(self.rfile.read(length))

        self.respond({
            "received": data
        })

server = HTTPServer(("127.0.0.1", 8080), Handler)

print("Mock API listening on port 8080", flush=True)

server.serve_forever()