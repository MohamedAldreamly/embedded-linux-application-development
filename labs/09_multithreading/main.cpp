/*
 * Project     : Embedded Linux Application Development
 * Lab         : 09 - Multithreading & Synchronization
 * File        : main.cpp
 * Author      : Mohamed Aldreamly
 * Target      : NXP i.MX8MP EVK (QEMU)
 */

#include <iostream>
#include <thread>
#include <chrono>
#include <string>
#include <unistd.h>
#include <functional>
#include <cstdio>
#include <mutex>
#include <atomic>
#include <condition_variable>
#include <queue>

#include <pthread.h>
#include <signal.h>
#include <cstring>
#include <system_error>

namespace {

void worker_task()
{
    std::cout << "Worker: PID=" << getpid()
              << ", TID=" << gettid()
              << std::endl;

    std::this_thread::sleep_for(
        std::chrono::seconds(30)
    );
}

int run_create()
{
    std::cout << "Main: PID=" << getpid()
              << ", TID=" << gettid()
              << std::endl;

    // Create a new thread.
    std::thread worker(worker_task);

    // Wait for the worker to finish.
    worker.join();

    std::cout << "Worker finished\n";

    return 0;
}

void lifecycle_worker()
{
    std::puts("Worker started");

    std::this_thread::sleep_for(
        std::chrono::seconds(5)
    );

    std::puts("Worker finished");
}

int run_join()
{
    std::thread worker(lifecycle_worker);

    std::cout << "Press Enter to join..." << std::endl;
    std::cin.get();

    std::printf("Before join: %s\n",
                worker.joinable() ? "true" : "false");

    worker.join();

    std::printf("After join: %s\n",
                worker.joinable() ? "true" : "false");

    return 0;
}

int run_detach()
{
    {
        std::thread worker(lifecycle_worker);

        worker.detach();

        std::printf("Joinable: %s\n",
                    worker.joinable() ? "true" : "false");

    } // Thread object is destroyed here.

    std::puts("Thread object destroyed");

    std::cout << "Press Enter to exit..." << std::endl;
    std::cin.get();

    return 0;
}

void update_value(int& value)
{
    value = 200;

    std::cout << "Worker: value=" << value
              << ", Address=" << &value
              << std::endl;
}

int run_shared()
{
    int value = 100;

    std::cout << "Before: value=" << value
              << ", Address=" << &value
              << std::endl;

    std::thread worker(update_value, std::ref(value));

    worker.join();

    std::cout << "After: value=" << value
              << ", Address=" << &value
              << std::endl;

    return 0;
}

constexpr int ITERATIONS = 1000000;

void increment_counter(int& counter)
{
    for (int i = 0; i < ITERATIONS; ++i) {
        ++counter;
    }
}

int run_race()
{
    int counter = 0;

    std::thread t1(increment_counter, std::ref(counter));
    std::thread t2(increment_counter, std::ref(counter));

    t1.join();
    t2.join();

    std::cout << "Expected: " << ITERATIONS * 2 << '\n';
    std::cout << "Actual:   " << counter << '\n';

    return 0;
}

void increment_safe(int& counter, std::mutex& mtx)
{
    for (int i = 0; i < ITERATIONS; ++i) {

        std::lock_guard<std::mutex> lock(mtx);

        ++counter;
    }
}

int run_mutex()
{
    int counter = 0;
    std::mutex mtx;

    std::thread t1(increment_safe,
                   std::ref(counter),
                   std::ref(mtx));

    std::thread t2(increment_safe,
                   std::ref(counter),
                   std::ref(mtx));

    t1.join();
    t2.join();

    std::cout << "Expected: " << ITERATIONS * 2 << '\n';
    std::cout << "Actual:   " << counter << '\n';

    return counter == ITERATIONS * 2 ? 0 : 1;
}

void lock_worker(std::mutex& mtx)
{
    std::unique_lock<std::mutex> lock(
        mtx, std::defer_lock
    );

    if (!lock.try_lock()) {
        std::puts("Worker: Mutex busy");
        std::puts("Worker: Waiting for mutex...");

        lock.lock();
    }

    std::puts("Worker: Mutex acquired");

    // Automatically unlocked on scope exit.
}

int run_unique_lock()
{
    std::mutex mtx;

    std::unique_lock<std::mutex> lock(mtx);

    std::puts("Main: Mutex acquired");

    std::thread worker(lock_worker, std::ref(mtx));

    std::puts("Press Enter to release mutex...");
    std::cin.get();

    lock.unlock();

    worker.join();

    return 0;
}

void increment_atomic(std::atomic<int>& counter)
{
    for (int i = 0; i < ITERATIONS; ++i) {
        counter.fetch_add(1);
    }
}

int run_atomic()
{
    std::atomic<int> counter{0};

    std::thread t1(increment_atomic, std::ref(counter));
    std::thread t2(increment_atomic, std::ref(counter));

    t1.join();
    t2.join();

    const int result = counter.load();

    std::cout << "Expected: " << ITERATIONS * 2 << '\n';
    std::cout << "Actual:   " << result << '\n';

    std::cout << "Lock-free: "
              << std::boolalpha
              << counter.is_lock_free() << '\n';

    return result == ITERATIONS * 2 ? 0 : 1;
}

struct SharedData {
    std::mutex mtx;
    std::condition_variable cv;

    bool ready = false;
    int temperature = 0;
};

void wait_for_data(SharedData& data, int id)
{
    std::unique_lock<std::mutex> lock(data.mtx);

    std::printf("Worker %d: Waiting...\n", id);

    data.cv.wait(lock, [&data]() {
        return data.ready;
    });

    const int temperature = data.temperature;

    lock.unlock();

    std::printf("Worker %d: Temperature = %d\n",
                id, temperature);
}

void set_temperature(SharedData& data, int value)
{
    std::lock_guard<std::mutex> lock(data.mtx);

    data.temperature = value;
    data.ready = true;
}

int run_condition()
{
    SharedData data;

    std::thread worker(wait_for_data, std::ref(data), 1);

    std::cout << "Press Enter to publish data..." << std::endl;
    std::cin.get();

    set_temperature(data, 28);

    data.cv.notify_one();

    worker.join();

    return 0;
}

int run_condition_all()
{
    SharedData data;

    std::thread t1(wait_for_data, std::ref(data), 1);
    std::thread t2(wait_for_data, std::ref(data), 2);

    std::cout << "Press Enter to notify all..." << std::endl;
    std::cin.get();

    set_temperature(data, 30);

    data.cv.notify_all();

    t1.join();
    t2.join();

    return 0;
}

int run_condition_timeout()
{
    SharedData data;

    std::unique_lock<std::mutex> lock(data.mtx);

    std::puts("Waiting for data (5 seconds)...");

    const bool received = data.cv.wait_for(
        lock,
        std::chrono::seconds(5),
        [&data]() {
            return data.ready;
        }
    );

    if (!received) {
        std::puts("Timeout: No data received");
        return 0;
    }

    std::puts("Unexpected data received");

    return 1;
}

struct DataQueue {
    std::queue<int> queue;

    std::mutex mtx;
    std::condition_variable cv;

    bool finished = false;
};

void producer(DataQueue& data)
{
    for (int i = 1; i <= 5; ++i) {

        const int value = 25 + i;

        {
            std::lock_guard<std::mutex> lock(data.mtx);

            data.queue.push(value);
        }

        std::printf("Producer: %d\n", value);

        data.cv.notify_one();

        std::this_thread::sleep_for(
            std::chrono::seconds(1)
        );
    }

    {
        std::lock_guard<std::mutex> lock(data.mtx);

        data.finished = true;
    }

    data.cv.notify_all();
}

void consumer(DataQueue& data)
{
    while (true) {

        std::unique_lock<std::mutex> lock(data.mtx);

        data.cv.wait(lock, [&data]() {
            return !data.queue.empty() || data.finished;
        });

        if (data.queue.empty() && data.finished) {
            break;
        }

        const int value = data.queue.front();

        data.queue.pop();

        lock.unlock();

        std::printf("Consumer: %d\n", value);
    }

    std::puts("Consumer finished");
}

int run_queue()
{
    DataQueue data;

    std::thread p(producer, std::ref(data));
    std::thread c(consumer, std::ref(data));

    p.join();
    c.join();

    std::puts("All threads finished");

    return 0;
}

void deadlock_worker(std::mutex& first,
                     std::mutex& second,
                     std::atomic<int>& acquired,
                     int id)
{
    std::lock_guard<std::mutex> lock1(first);

    std::printf("Worker %d: First mutex acquired\n", id);

    acquired.fetch_add(1);

    // Ensure both threads acquired their first mutex.
    while (acquired.load() != 2) {
        std::this_thread::sleep_for(
            std::chrono::milliseconds(10)
        );
    }

    std::printf("Worker %d: Waiting for second mutex\n", id);

    std::lock_guard<std::mutex> lock2(second);

    std::printf("Worker %d: Both mutexes acquired\n", id);
}

int run_deadlock()
{
    std::mutex mtx1;
    std::mutex mtx2;

    std::atomic<int> acquired{0};

    std::thread t1(deadlock_worker,
                   std::ref(mtx1),
                   std::ref(mtx2),
                   std::ref(acquired), 1);

    std::thread t2(deadlock_worker,
                   std::ref(mtx2),
                   std::ref(mtx1),
                   std::ref(acquired), 2);

    t1.join();
    t2.join();

    return 0;
}

void scoped_worker(std::mutex& first,
                   std::mutex& second,
                   int id)
{
    std::scoped_lock lock(first, second);

    std::printf("Worker %d: Both mutexes acquired\n", id);

    std::this_thread::sleep_for(
        std::chrono::seconds(1)
    );

    std::printf("Worker %d: Releasing mutexes\n", id);
}

int run_deadlock_free()
{
    std::mutex mtx1;
    std::mutex mtx2;

    std::thread t1(scoped_worker,
                   std::ref(mtx1),
                   std::ref(mtx2), 1);

    std::thread t2(scoped_worker,
                   std::ref(mtx2),
                   std::ref(mtx1), 2);

    t1.join();
    t2.join();

    std::puts("All workers finished");

    return 0;
}

struct ShutdownState {
    std::mutex mtx;
    std::condition_variable cv;

    bool stop = false;
};

void request_stop(ShutdownState& state)
{
    {
        std::lock_guard<std::mutex> lock(state.mtx);

        state.stop = true;
    }

    state.cv.notify_all();
}

void shutdown_worker(ShutdownState& state,
                     const char* name,
                     std::chrono::milliseconds period)
{
    std::unique_lock<std::mutex> lock(state.mtx);

    while (!state.stop) {

        const bool stopping = state.cv.wait_for(
            lock, period, [&state]() {
                return state.stop;
            }
        );

        if (stopping) {
            break;
        }

        lock.unlock();

        // Simulate periodic application work.
        std::printf("%s: Working...\n", name);

        lock.lock();
    }

    lock.unlock();

    std::printf("%s: Stopped\n", name);
}

int run_shutdown()
{
    sigset_t signals;

    if (sigemptyset(&signals) == -1 ||
        sigaddset(&signals, SIGINT) == -1 ||
        sigaddset(&signals, SIGTERM) == -1) {

        std::perror("Signal set");
        return 1;
    }

    // Block signals before creating threads.
    int rc = pthread_sigmask(SIG_BLOCK, &signals, nullptr);

    if (rc != 0) {
        std::cerr << std::strerror(rc) << '\n';
        return 1;
    }

    ShutdownState state;

    std::thread sensor;
    std::thread network;

    bool success = true;

    try {
        sensor = std::thread(
            shutdown_worker, std::ref(state),
            "Sensor", std::chrono::milliseconds(1000)
        );

        network = std::thread(
            shutdown_worker, std::ref(state),
            "Network", std::chrono::milliseconds(2000)
        );

        std::cout << "PID: " << getpid() << '\n';
        std::cout << "Waiting for SIGINT or SIGTERM..."
                  << std::endl;

        int received_signal = 0;

        rc = sigwait(&signals, &received_signal);

        if (rc == 0) {
            std::cout << "Received signal: "
                      << received_signal << '\n';
        } else {
            std::cerr << std::strerror(rc) << '\n';
            success = false;
        }
    }
    catch (const std::system_error& error) {
        std::cerr << error.what() << '\n';
        success = false;
    }

    // Stop and wake all workers.
    request_stop(state);

    if (sensor.joinable())
        sensor.join();

    if (network.joinable())
        network.join();

    std::puts("Graceful shutdown completed");

    return success ? 0 : 1;
}

} // namespace

int main(int argc, char* argv[])
{
    if (argc == 2 && std::string(argv[1]) == "create") {
        return run_create();
    }

    if (argc == 2 && std::string(argv[1]) == "join") {
        return run_join();
    }

    if (argc == 2 && std::string(argv[1]) == "detach") {
        return run_detach();
    }

    if (argc == 2 && std::string(argv[1]) == "shared") {
        return run_shared();
    }

    if (argc == 2 && std::string(argv[1]) == "race") {
        return run_race();
    }

    if (argc == 2 && std::string(argv[1]) == "mutex") {
        return run_mutex();
    }

    if (argc == 2 && std::string(argv[1]) == "atomic") {
        return run_atomic();
    }

    if (argc == 2 && std::string(argv[1]) == "condition") {
        return run_condition();
    }

    if (argc == 2 && std::string(argv[1]) == "condition_all") {
        return run_condition_all();
    }

    if (argc == 2 && std::string(argv[1]) == "condition_timeout") {
        return run_condition_timeout();
    }

    if (argc == 2 && std::string(argv[1]) == "queue") {
        return run_queue();
    }

    if (argc == 2 && std::string(argv[1]) == "deadlock") {
        return run_deadlock();
    }

    if (argc == 2 && std::string(argv[1]) == "deadlock_free") {
        return run_deadlock_free();
    }

    if (argc == 2 && std::string(argv[1]) == "unique") {
        return run_unique_lock();
    } 

    if (argc == 2 && std::string(argv[1]) == "shutdown") {
        return run_shutdown();
    }

    std::cerr << "Usage: " << argv[0] << " create|join|detach|shared|race|mutex|atomic|condition|condition_all|condition_timeout|queue|deadlock|deadlock_free|unique\n";
    return 1;
}