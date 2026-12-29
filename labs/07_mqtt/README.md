# Lab 07 - MQTT Communication

## Overview

This lab demonstrates MQTT communication in an Embedded Linux
environment using C++17, Eclipse Mosquitto, and libmosquitto.

The application supports publishing, subscribing, and simultaneous
bidirectional communication using an asynchronous network thread.

## Environment

- Target: NXP i.MX8MP EVK (QEMU)
- Operating System: Debian 12 ARM64
- Language: C++17
- Library: libmosquitto
- Broker: Eclipse Mosquitto
- Protocol: MQTT 3.1.1
- Broker Address: 127.0.0.1:1883
- QoS: 1
- Keep Alive: 60 seconds

## Project Structure

```text
07_mqtt/
├── main.cpp
├── README.md
├── result.txt
└── run.bat
```

## Application Modes

| Mode | Publish Topic | Subscribe Topic |
|------|---------------|-----------------|
| pub  | lab/temperature | - |
| sub  | - | lab/temperature |
| both | lab/temperature | lab/command |

Publisher mode sends a single simulated temperature measurement.

Combined mode publishes temperature measurements every two seconds
and receives incoming commands concurrently.

## System Architecture

```mermaid
flowchart TD
    A[Windows MQTT Client] <-->|SSH Tunnel| B
    B[Mosquitto Broker]
    B <-->|MQTT over TCP| C[C++ MQTT Application]

    subgraph Application
        C --> D[Main Thread]
        C --> E[MQTT Network Thread]
        D <--> F[Atomic Application State]
        E <--> F
    end
```

### Main Thread

Responsible for:

- Parsing application mode.
- Initializing the MQTT client.
- Simulating sensor measurements.
- Scheduling periodic publications.
- Monitoring application state.
- Handling timeouts and graceful shutdown.

### MQTT Network Thread

Created by `mosquitto_loop_start()`.

Responsible for:

- Processing incoming and outgoing MQTT packets.
- Executing MQTT callbacks.
- Maintaining the connection.
- Processing acknowledgments.
- Automatic reconnection after connection loss.

### Shared Application State

Communication between the main thread and the network thread
is implemented using atomic Boolean variables.

| Variable | Purpose |
|----------|---------|
| ready | Client connection and subscription readiness |
| failed | Application failure detection |
| pending | Outstanding publication |
| acknowledged | Publication acknowledgment received |
| stop_requested | Graceful shutdown request |

## MQTT API

| Function | Purpose |
|----------|---------|
| mosquitto_lib_init() | Initialize the library |
| mosquitto_new() | Create an MQTT client |
| mosquitto_int_option() | Configure protocol version |
| mosquitto_connect() | Initiate broker connection |
| mosquitto_loop_start() | Start the network thread |
| mosquitto_subscribe() | Request topic subscription |
| mosquitto_publish() | Queue a publication |
| mosquitto_reconnect_delay_set() | Configure reconnection strategy |
| mosquitto_strerror() | Convert library errors into readable messages |
| mosquitto_disconnect() | Request normal disconnection |
| mosquitto_loop_stop() | Stop the network thread |
| mosquitto_destroy() | Release client resources |
| mosquitto_lib_cleanup() | Release library resources |

## Connection and Communication Sequence

```mermaid
sequenceDiagram
    participant M as Main Thread
    participant N as MQTT Network Thread
    participant B as MQTT Broker

    M->>M: mosquitto_lib_init()
    M->>M: mosquitto_new()
    M->>M: Register callbacks
    M->>B: CONNECT
    M->>N: mosquitto_loop_start()

    B-->>N: CONNACK
    N->>N: on_connect()
    N->>B: SUBSCRIBE
    B-->>N: SUBACK
    N->>N: on_subscribe()
    N->>M: ready = true

    M->>N: mosquitto_publish()
    N->>B: PUBLISH
    B-->>N: PUBACK
    N->>N: on_publish()
    N->>M: pending = false

    B->>N: Incoming PUBLISH
    N->>N: on_message()
    N->>B: PUBACK
```

This sequence represents combined mode using QoS 1.

## MQTT Callbacks

| Callback | Trigger | Application Behavior |
|----------|---------|----------------------|
| on_connect | CONNACK received | Validate connection and request subscription |
| on_subscribe | SUBACK received | Validate granted QoS and mark client ready |
| on_publish | Publication confirmed | Clear pending publication state |
| on_message | Incoming message | Extract and display topic and payload |
| on_disconnect | Connection closed or lost | Clear readiness and report connection status |

## Connection Recovery

Automatic reconnection is configured using:

```cpp
mosquitto_reconnect_delay_set(client, 1, 30, true);
```

After a successful reconnection, the application subscribes again
because clean sessions are enabled.

## Graceful Shutdown

SIGINT and SIGTERM are handled using an atomic shutdown flag.

The signal handler only requests termination. Resource cleanup
is performed by the main thread.

```mermaid
flowchart TD
    A[SIGINT or SIGTERM] --> B[Set stop_requested]
    B --> C[Exit main loop]
    C --> D[Wait for pending publication]
    D --> E[mosquitto_disconnect]
    E --> F[mosquitto_loop_stop]
    F --> G[mosquitto_destroy]
    G --> H[mosquitto_lib_cleanup]
```

## Build and Run

The run.bat script automates source transfer, native ARM64
compilation on the target, and application execution through SSH.

```cmd
run.bat pub
run.bat sub
run.bat both
```

## Remote Communication

Windows MQTT clients communicate with the broker running inside
QEMU through SSH local port forwarding.

```text
Windows MQTT Client
    127.0.0.1:18883
           |
      SSH Tunnel
       Port 2222
           |
    Mosquitto Broker
    127.0.0.1:1883
           |
    C++ Application
```

The SSH tunnel is established using:

```cmd
ssh -N -L 127.0.0.1:18883:127.0.0.1:1883 -i "%USERPROFILE%\.ssh\id_ed25519_nxp" -p 2222 debian@127.0.0.1
```

## Test Results

| Test | Result |
|------|--------|
| Publisher Mode | PASS |
| Subscriber Mode | PASS |
| Combined Mode | PASS |
| QoS 1 Acknowledgments | PASS |
| Bidirectional Communication | PASS |
| Graceful Shutdown | PASS |
| Automatic Reconnection | PASS |
| Automatic Resubscription | PASS |
| Retained Message Delivery (CLI) | PASS |
| Last Will and Testament (CLI) | PASS |
| Windows to QEMU | PASS |
| QEMU to Windows | PASS |

Detailed execution logs are provided in result.txt.

## Scope and Limitations

- Sensor measurements are simulated.
- Incoming commands are displayed, not executed.
- Retained messages and LWT were tested using CLI tools.
- Initial broker connection must succeed.
- MQTT authentication, TLS, persistent sessions, and JSON
  integration are reserved for future projects.

## References

- [Mosquitto C API](https://mosquitto.org/api/)
- [Eclipse Mosquitto](https://mosquitto.org/)
- [MQTT 3.1.1 Specification](https://docs.oasis-open.org/mqtt/mqtt/v3.1.1/os/mqtt-v3.1.1-os.html)