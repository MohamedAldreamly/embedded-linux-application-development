/*
 * Project     : Embedded Linux Application Development
 * Lab         : 07 - MQTT Communication
 * File        : main.cpp
 * Author      : Mohamed Aldreamly
 * Target      : NXP i.MX8MP EVK (QEMU)
 * Description : MQTT publisher, subscriber and combined client.
 * Reference   : https://mosquitto.org/api/
 */

#include <atomic>
#include <chrono>
#include <csignal>
#include <iostream>
#include <string>
#include <thread>
#include <mosquitto.h>

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr const char* BROKER = "127.0.0.1";
constexpr int PORT = 1883;
constexpr int KEEP_ALIVE = 60;
constexpr int QOS = 1;
constexpr const char* TEMPERATURE_TOPIC = "lab/temperature";
constexpr const char* COMMAND_TOPIC = "lab/command";

enum class Mode { Pub, Sub, Both };

// Shared between the main thread and the MQTT network thread.
struct AppState {
    Mode mode;
    std::atomic<bool> ready{false};
    std::atomic<bool> failed{false};
    std::atomic<bool> pending{false};
    std::atomic<bool> acknowledged{false};
};

std::atomic<bool> stop_requested{false};
static_assert(std::atomic<bool>::is_always_lock_free);

void handle_signal(int)
{
    stop_requested.store(true, std::memory_order_relaxed);
}

bool check(int rc, const char* operation)
{
    if (rc == MOSQ_ERR_SUCCESS) return true;
    std::cerr << operation << ": " << mosquitto_strerror(rc) << '\n';
    return false;
}

void on_connect(struct mosquitto* client, void* userdata, int rc)
{
    auto& state = *static_cast<AppState*>(userdata);
    state.ready = false;

    if (rc != 0) {
        std::cerr << "Connection rejected: " << rc << '\n';
        state.failed = true;
        return;
    }

    std::cout << "Connected to MQTT Broker\n";

    if (state.mode == Mode::Pub) {
        state.ready = true;
        return;
    }

    // Clean session: subscribe again after every successful reconnect.
    const char* topic = state.mode == Mode::Sub
                      ? TEMPERATURE_TOPIC : COMMAND_TOPIC;

    if (!check(mosquitto_subscribe(client, nullptr, topic, QOS),
               "Subscribe")) {
        state.failed = true;
    }
}

void on_subscribe(struct mosquitto*, void* userdata, int mid,
                  int count, const int* granted_qos)
{
    auto& state = *static_cast<AppState*>(userdata);

    if (count != 1 || granted_qos[0] < 0 || granted_qos[0] > 2) {
        std::cerr << "Subscription rejected\n";
        state.failed = true;
        return;
    }

    std::cout << "Subscribed: MID=" << mid
              << ", QoS=" << granted_qos[0] << '\n';
    state.ready = true;
}

void on_publish(struct mosquitto*, void* userdata, int mid)
{
    auto& state = *static_cast<AppState*>(userdata);

    std::cout << "PUBACK received: MID=" << mid << '\n';
    state.acknowledged = true;
    state.pending = false;
}

void on_message(struct mosquitto*, void*,
                const struct mosquitto_message* message)
{
    std::string payload;

    if (message->payloadlen > 0) {
        payload.assign(static_cast<const char*>(message->payload),
                       static_cast<std::size_t>(message->payloadlen));
    }

    std::cout << "Received [" << message->topic << "]: "
              << payload << ", QoS=" << message->qos
              << ", Retain=" << message->retain << '\n';
}

void on_disconnect(struct mosquitto*, void* userdata, int rc)
{
    auto& state = *static_cast<AppState*>(userdata);
    state.ready = false;

    if (rc == 0) {
        std::cout << "Disconnected normally\n";
    } else {
        std::cout << "Connection lost: " << rc
                  << "; network loop can reconnect\n";
    }
}

bool publish_temperature(struct mosquitto* client, AppState& state)
{
    const std::string payload = "28.5";

    // Set before calling publish: the network thread may receive PUBACK quickly.
    state.pending = true;
    int rc = mosquitto_publish(client, nullptr, TEMPERATURE_TOPIC,
                               static_cast<int>(payload.size()),
                               payload.data(), QOS, false);

    if (!check(rc, "Publish")) {
        state.pending = false;
        return false;
    }

    return true;
}

} // namespace

int main(int argc, char* argv[])
{
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " pub|sub|both\n";
        return 1;
    }

    const std::string mode = argv[1];
    Mode selected;

    if (mode == "pub") selected = Mode::Pub;
    else if (mode == "sub") selected = Mode::Sub;
    else if (mode == "both") selected = Mode::Both;
    else {
        std::cerr << "Invalid mode: " << mode << '\n';
        return 1;
    }

    AppState state{selected};
    const std::string id = "lab07-" + mode;

    if (mosquitto_lib_init() != MOSQ_ERR_SUCCESS) {
        std::cerr << "Library initialization failed\n";
        return 1;
    }

    struct mosquitto* client = mosquitto_new(id.c_str(), true, &state);

    if (!client) {
        std::cerr << "Client creation failed\n";
        mosquitto_lib_cleanup();
        return 1;
    }

    mosquitto_connect_callback_set(client, on_connect);
    mosquitto_subscribe_callback_set(client, on_subscribe);
    mosquitto_message_callback_set(client, on_message);
    mosquitto_publish_callback_set(client, on_publish);
    mosquitto_disconnect_callback_set(client, on_disconnect);

    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);

    if (!check(mosquitto_int_option(client, MOSQ_OPT_PROTOCOL_VERSION,
                                    MQTT_PROTOCOL_V311), "Protocol version") ||
        !check(mosquitto_reconnect_delay_set(client, 1, 30, true), "Reconnect") ||
        !check(mosquitto_connect(client, BROKER, PORT, KEEP_ALIVE), "Connect") ||
        !check(mosquitto_loop_start(client), "Network loop start")) {
        mosquitto_destroy(client);
        mosquitto_lib_cleanup();
        return 1;
    }

    // Main thread: simulate a sensor, while the network thread handles MQTT.
    bool sent = false;
    bool success = true;
    auto next_publish = Clock::now();
    const auto deadline = Clock::now() + 10s;

    while (!stop_requested && !state.failed) {
        const auto now = Clock::now();

        if (selected == Mode::Pub && state.acknowledged) break;

        if (selected == Mode::Pub && now >= deadline) {
            std::cerr << "Publish confirmation timed out\n";
            success = false;
            break;
        }

        if (selected != Mode::Sub && state.ready && !state.pending &&
            now >= next_publish && (!sent || selected == Mode::Both)) {
            if (!publish_temperature(client, state)) {
                success = false;
                break;
            }

            sent = true;
            next_publish = now + 2s;
        }

        // Do not busy-wait while the network thread processes events.
        std::this_thread::sleep_for(50ms);
    }

    if (state.failed || (selected == Mode::Pub && !state.acknowledged)) {
        success = false;
    }

    // Give an outstanding publication a brief chance to complete on shutdown.
    const auto shutdown_deadline = Clock::now() + 2s;
    while (state.pending && state.ready && !state.failed &&
           Clock::now() < shutdown_deadline) {
        std::this_thread::sleep_for(50ms);
    }
    if (state.pending) {
        std::cerr << "Closing with unconfirmed publication\n";
        success = false;
    }

    int rc = mosquitto_disconnect(client);
    if (rc != MOSQ_ERR_SUCCESS && rc != MOSQ_ERR_NO_CONN) {
        check(rc, "Disconnect");
        success = false;
    }

    if (!check(mosquitto_loop_stop(client, rc != MOSQ_ERR_SUCCESS),
               "Network loop stop")) {
        success = false;
    }

    mosquitto_destroy(client);
    mosquitto_lib_cleanup();

    return success ? 0 : 1;
}
