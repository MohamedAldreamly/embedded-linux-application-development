import socket
import time

HOST = "127.0.0.1"
PORT = 4444

GPIO_PATH = "/machine/soc/gpio1"
GPIO_LINE = 7
DELAY = 1

with socket.create_connection((HOST, PORT), timeout=10) as sock:
    reader = sock.makefile("rb")

    for value in (0, 1, 0):
        command = (
            f"set_irq_in {GPIO_PATH} "
            f"unnamed-gpio-in {GPIO_LINE} {value}"
        )

        sock.sendall((command + "\n").encode())

        response = reader.readline().decode().strip()

        print(f"GPIO {GPIO_LINE} = {value}: {response}")

        if not response.startswith("OK"):
            raise RuntimeError(response)

        time.sleep(DELAY)