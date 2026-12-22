import socket
import json

HOST = "127.0.0.1"
PORT = 4445

with socket.create_connection((HOST, PORT), timeout=10) as sock:
    reader = sock.makefile("rb")

    # Receive QMP greeting
    reader.readline()

    def execute(command, arguments=None):
        request = {"execute": command}

        if arguments is not None:
            request["arguments"] = arguments

        sock.sendall(
            (json.dumps(request) + "\n").encode()
        )

        while True:
            reply = json.loads(reader.readline())

            if "error" in reply:
                raise RuntimeError(reply["error"])

            if "return" in reply:
                return reply["return"]

    execute("qmp_capabilities")

    tree = execute(
        "human-monitor-command",
        {"command-line": "info qom-tree"}
    )

    print(tree)