# Lab 06 - HTTP Communication

## Overview

This lab demonstrates HTTP client communication in an Embedded
Linux environment using C++17 and libcurl.

A local Python Mock API is used to test HTTP GET and POST
requests, JSON data exchange, response callbacks, and HTTP
error handling without requiring an external backend.

## Environment

- Target: NXP i.MX8MP EVK (QEMU)
- Operating System: Debian 12 ARM64
- Language: C++17
- HTTP Library: libcurl v7.88.1
- Server: Python Mock API
- Protocol: HTTP/1.1
- Server Address: 127.0.0.1:8080

## Project Structure

```text
06_http/
├── main.cpp
├── mock_api.py
├── README.md
├── result.txt
└── run.bat
```

## System Architecture

```mermaid
flowchart TD
    subgraph Windows Host
        A[run.bat]
    end

    A -->|SSH and SCP| B

    subgraph QEMU - Debian ARM64
        B[C++ Application]
        B --> C[libcurl Easy Interface]
        C <-->|HTTP over TCP| D[Python Mock API]
        D --> E[Request Handler]
        E --> F[JSON Response]
    end
```

### C++ Application

Responsible for:

- Selecting GET or POST mode.
- Initializing and configuring libcurl.
- Preparing HTTP requests and JSON payloads.
- Receiving response data through callbacks.
- Processing HTTP status codes.
- Handling communication failures.
- Releasing allocated resources.

### Python Mock API

Responsible for:

- Listening on TCP port 8080.
- Processing HTTP GET and POST requests.
- Returning simulated device status.
- Receiving telemetry JSON payloads.
- Generating HTTP responses.
- Returning HTTP 404 for an invalid GET endpoint.

## API Endpoints

| Method | Endpoint | Description |
|--------|----------|-------------|
| GET | /status | Retrieve simulated device status |
| POST | /telemetry | Submit sensor measurements |

### GET Response Example

```json
{
    "temperature": 25,
    "status": "online"
}
```

### POST Request Example

```json
{
    "temperature": 28,
    "humidity": 65
}
```

### POST Response Example

```json
{
    "received": {
        "temperature": 28,
        "humidity": 65
    }
}
```

## libcurl API

| Function | Purpose |
|----------|---------|
| curl_global_init() | Initialize libcurl resources |
| curl_easy_init() | Create an Easy Handle |
| curl_easy_setopt() | Configure transfer options |
| curl_easy_perform() | Execute the HTTP transfer |
| curl_easy_getinfo() | Retrieve transfer information |
| curl_easy_strerror() | Convert library errors into readable messages |
| curl_slist_append() | Create HTTP header entries |
| curl_slist_free_all() | Release the header list |
| curl_easy_cleanup() | Release Easy Handle resources |
| curl_global_cleanup() | Release global library resources |

## HTTP Configuration

| Option | Purpose |
|--------|---------|
| CURLOPT_URL | Configure the destination URL |
| CURLOPT_HTTPGET | Select GET method |
| CURLOPT_POST | Select POST method |
| CURLOPT_POSTFIELDS | Provide the POST request body |
| CURLOPT_HTTPHEADER | Configure HTTP request headers |
| CURLOPT_TIMEOUT | Limit transfer duration to 5 seconds |
| CURLOPT_WRITEFUNCTION | Register the response callback |
| CURLOPT_WRITEDATA | Pass application data to the callback |

## HTTP Communication Sequence

```mermaid
sequenceDiagram
    participant A as C++ Application
    participant L as libcurl
    participant S as Python Mock API
    participant C as Write Callback

    A->>L: curl_global_init()
    A->>L: curl_easy_init()
    A->>L: curl_easy_setopt()

    Note over A,L: Configure URL, method, headers and callback

    A->>L: curl_easy_perform()
    L->>S: TCP Connection
    L->>S: HTTP Request
    S->>S: Process Method and Endpoint
    S-->>L: HTTP Response
    L->>C: Received data chunk
    C->>C: Append data to response string
    C-->>L: Number of processed bytes
    L-->>A: CURLcode

    A->>L: curl_easy_getinfo()
    L-->>A: HTTP Status Code

    A->>L: curl_easy_cleanup()
    A->>L: curl_global_cleanup()
```

## Response Callback

The response body is received through a custom write callback.

```cpp
size_t write_callback(char* data, size_t size,
                      size_t nmemb, void* userdata)
{
    size_t bytes = size * nmemb;

    auto* response = static_cast<std::string*>(userdata);
    response->append(data, bytes);

    return bytes;
}
```

### Callback Configuration

```cpp
curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION,
                 write_callback);

curl_easy_setopt(curl, CURLOPT_WRITEDATA,
                 &response);
```

The callback may be invoked multiple times during a transfer.

Each received data chunk is appended to the response string.
The callback returns the number of processed bytes to libcurl.

The userdata pointer connects the callback to the application's
response buffer.

## POST Request Handling

The POST request uses a JSON payload and a custom HTTP header.

```cpp
headers = curl_slist_append(
    headers, "Content-Type: application/json"
);

curl_easy_setopt(curl, CURLOPT_POST, 1L);
curl_easy_setopt(curl, CURLOPT_POSTFIELDS, payload.c_str());
curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
```

The payload and header list remain valid throughout the transfer.

Allocated header resources are released after the request.

## Error Handling

Two different result types are handled by the application.

### Transport Result

```cpp
CURLcode result = curl_easy_perform(curl);
```

Indicates whether libcurl successfully completed the transfer.

### HTTP Result

```cpp
curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE,
                  &statusCode);
```

Indicates the server's response status.

For example, a successful HTTP transfer can return HTTP 404
when the requested endpoint does not exist.

The application is designed to return success for the expected
HTTP 200 response and failure for transport or HTTP errors.

### Timeout

```cpp
curl_easy_setopt(curl, CURLOPT_TIMEOUT, 5L);
```

Limits the total transfer duration to five seconds.

## Build and Run

The run.bat script automates source transfer, native compilation
on the ARM64 target, and remote execution through SSH.

Start the Mock API:

```cmd
run.bat server
```

Execute a GET request:

```cmd
run.bat get
```

Execute a POST request:

```cmd
run.bat post
```

## Test Results

| Test | Result |
|------|--------|
| libcurl Installation and Verification | PASS |
| Mock Server Startup | PASS |
| Automated Source Transfer and Build | PASS |
| HTTP GET Request | PASS |
| HTTP POST Request | PASS |
| JSON Data Exchange | PASS |
| Response Callback | PASS |
| HTTP 404 Response Detection | PASS |
| Successful Request Exit Code | PASS |
| HTTP Error Exit Code | Not verified |
| Connection Failure Handling | Implemented, not verified |
| Transfer Timeout | Configured, not verified |

Detailed execution logs are provided in result.txt.

## Scope and Limitations

- The application uses the blocking libcurl Easy Interface.
- Sensor measurements are simulated.
- The server is intended for local testing and development.
- The API uses HTTP without TLS or authentication.
- Production backend integration is outside the scope of this lab.

## References

- [libcurl API](https://curl.se/libcurl/c/)
- [libcurl Easy Interface](https://curl.se/libcurl/c/libcurl-easy.html)
- [Python HTTP Server](https://docs.python.org/3.11/library/http.server.html)
- [HTTP Semantics - RFC 9110](https://www.rfc-editor.org/rfc/rfc9110)