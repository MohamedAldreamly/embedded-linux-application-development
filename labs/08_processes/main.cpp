/*
 * Project     : Embedded Linux Application Development
 * Lab         : 08 - Linux Process Management
 * File        : main.cpp
 * Author      : Mohamed Aldreamly
 * Target      : NXP i.MX8MP EVK (QEMU)
 * Description : Process identification and management.
 */

#include <iostream>
#include <string>
#include <cstdlib>
#include <sys/types.h>
#include <unistd.h>

#include <cstdio>
#include <cerrno>
#include <sys/wait.h>

#include <signal.h>

namespace {

int run_info()
{
    const pid_t pid = getpid();
    const pid_t ppid = getppid();

    std::cout << "Process ID: " << pid << '\n';
    std::cout << "Parent Process ID: " << ppid << '\n';

    std::cout << "Press Enter to exit..." << std::flush;
    std::cin.get();

    return EXIT_SUCCESS;
}

int run_fork()
{
    std::cout << "Before fork: PID=" << getpid()
              << std::endl;

    const pid_t child_pid = fork();

    if (child_pid < 0) {
        std::perror("fork failed");
        return EXIT_FAILURE;
    }

    // Child process
    if (child_pid == 0) {

        std::cout << "Child: PID=" << getpid()
                  << ", PPID=" << getppid()
                  << std::endl;

        std::cout << "Press Enter to terminate child..."
                  << std::flush;

        std::cin.get();

        _exit(EXIT_SUCCESS);
    }

    // Parent process
    std::cout << "Parent: PID=" << getpid()
              << ", Child PID=" << child_pid
              << std::endl;

    int status = 0;
    pid_t result;

    do {
        result = waitpid(child_pid, &status, 0);
    } while (result == -1 && errno == EINTR);

    if (result == -1) {
        std::perror("waitpid failed");
        return EXIT_FAILURE;
    }

    std::cout << "Child process terminated\n";

    return (WIFEXITED(status) &&
            WEXITSTATUS(status) == 0)
            ? EXIT_SUCCESS : EXIT_FAILURE;
}

int run_memory()
{
    int value = 100;

    std::cout << "Before fork: value=" << value
              << ", Address=" << &value
              << std::endl;

    const pid_t child_pid = fork();

    if (child_pid < 0) {
        std::perror("fork failed");
        return EXIT_FAILURE;
    }

    if (child_pid == 0) {

        value = 200;

        std::cout << "Child: value=" << value
                  << ", Address=" << &value
                  << std::endl;

        _exit(EXIT_SUCCESS);
    }

    int status = 0;
    pid_t result;

    do {
        result = waitpid(child_pid, &status, 0);
    } while (result == -1 && errno == EINTR);

    if (result == -1) {
        std::perror("waitpid failed");
        return EXIT_FAILURE;
    }

    std::cout << "Parent: value=" << value
              << ", Address=" << &value
              << std::endl;

    return (WIFEXITED(status) &&
            WEXITSTATUS(status) == 0 &&
            value == 100)
            ? EXIT_SUCCESS : EXIT_FAILURE;
}

int run_fd()
{
    char path[] = "/tmp/lab08-fd-XXXXXX";

    int fd = mkstemp(path);

    if (fd < 0) {
        std::perror("mkstemp failed");
        return EXIT_FAILURE;
    }

    // Remove the temporary filename.
    if (unlink(path) < 0) {
        std::perror("unlink failed");
        close(fd);
        return EXIT_FAILURE;
    }

    if (write(fd, "ABCDEF", 6) != 6 ||
        lseek(fd, 0, SEEK_SET) == -1) {
        std::cerr << "File preparation failed\n";
        close(fd);
        return EXIT_FAILURE;
    }

    const pid_t child_pid = fork();

    if (child_pid < 0) {
        std::perror("fork failed");
        close(fd);
        return EXIT_FAILURE;
    }

    if (child_pid == 0) {
        char buffer[3];

        if (read(fd, buffer, sizeof(buffer)) != 3) {
            close(fd);
            _exit(EXIT_FAILURE);
        }

        std::cout << "Child read: "
                  << std::string(buffer, 3)
                  << std::endl;

        close(fd);
        _exit(EXIT_SUCCESS);
    }

    int status = 0;
    pid_t result;

    do {
        result = waitpid(child_pid, &status, 0);
    } while (result == -1 && errno == EINTR);

    if (result == -1 || !WIFEXITED(status) ||
        WEXITSTATUS(status) != 0) {
        close(fd);
        return EXIT_FAILURE;
    }

    std::cout << "Parent offset: "
              << lseek(fd, 0, SEEK_CUR) << '\n';

    char buffer[3];

    if (read(fd, buffer, sizeof(buffer)) != 3) {
        close(fd);
        return EXIT_FAILURE;
    }

    std::cout << "Parent read: "
              << std::string(buffer, 3)
              << '\n';

    close(fd);

    return EXIT_SUCCESS;
}

int run_exec(const char* program)
{
    const pid_t child_pid = fork();

    if (child_pid < 0) {
        std::perror("fork failed");
        return EXIT_FAILURE;
    }

    // Child process
    if (child_pid == 0) {

        std::cout << "Child before exec: PID="
                  << getpid() << std::endl;

        execlp(program, program, "30",
                static_cast<char*>(nullptr));

        // Reached only if exec fails
        std::perror("exec failed");
        _exit(127);
    }

    // Parent process
    std::cout << "Parent PID=" << getpid()
              << ", Child PID=" << child_pid
              << std::endl;

    int status = 0;
    pid_t result;

    do {
        result = waitpid(child_pid, &status, 0);
    } while (result == -1 && errno == EINTR);

    if (result == -1) {
        std::perror("waitpid failed");
        return EXIT_FAILURE;
    }

    if (WIFEXITED(status)) {
        const int code = WEXITSTATUS(status);

        std::cout << "Child exit code: " << code << '\n';

        return code == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    return EXIT_FAILURE;
}

int run_wait(bool nonblocking)
{
    const pid_t child_pid = fork();

    if (child_pid < 0) {
        std::perror("fork failed");
        return EXIT_FAILURE;
    }

    // Child process
    if (child_pid == 0) {

        std::cout << "Child started" << std::endl;

        sleep(5);

        std::cout << "Child finished" << std::endl;

        _exit(EXIT_SUCCESS);
    }

    // Parent process
    int status = 0;

    const int options = nonblocking ? WNOHANG : 0;

    while (true) {

        const pid_t result =
            waitpid(child_pid, &status, options);

        if (result > 0) {
            break;
        }

        if (result == 0) {
            std::cout << "Parent performing other tasks"
                      << std::endl;

            sleep(1);
            continue;
        }

        if (errno == EINTR) {
            continue;
        }

        std::perror("waitpid failed");
        return EXIT_FAILURE;
    }

    if (WIFEXITED(status)) {
        const int code = WEXITSTATUS(status);

        std::cout << "Child exit code: " << code
                  << '\n';

        return code == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    return EXIT_FAILURE;
}

int run_zombie()
{
    const pid_t child_pid = fork();

    if (child_pid < 0) {
        std::perror("fork failed");
        return EXIT_FAILURE;
    }

    if (child_pid == 0) {

        std::cout << "Child exiting: PID="
                  << getpid() << std::endl;

        _exit(42);
    }

    std::cout << "Parent PID=" << getpid()
              << ", Child PID=" << child_pid
              << std::endl;

    std::cout << "Press Enter to reap child..."
              << std::flush;

    std::cin.get();

    int status = 0;
    pid_t result;

    do {
        result = waitpid(child_pid, &status, 0);
    } while (result == -1 && errno == EINTR);

    if (result == -1) {
        std::perror("waitpid failed");
        return EXIT_FAILURE;
    }

    if (WIFEXITED(status)) {

        const int code = WEXITSTATUS(status);

        std::cout << "Child reaped. Exit code: "
                  << code << '\n';

        return code == 42 ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    return EXIT_FAILURE;
} 

int run_orphan()
{
    const pid_t parent_pid = fork();

    if (parent_pid < 0) {
        std::perror("fork failed");
        return EXIT_FAILURE;
    }

    // Intermediate parent
    if (parent_pid == 0) {

        const pid_t original_parent = getpid();

        const pid_t child_pid = fork();

        if (child_pid < 0) {
            std::perror("fork failed");
            _exit(EXIT_FAILURE);
        }

        // Child process
        if (child_pid == 0) {

            std::cout << "Child PID: " << getpid()
                      << std::endl;

            std::cout << "Original PPID: "
                      << original_parent << std::endl;

            // Wait for reparenting
            pid_t new_parent = getppid();

            for (int i = 0;
                 i < 5 && new_parent == original_parent;
                 ++i) {
                sleep(1);
                new_parent = getppid();
            }

            if (new_parent == original_parent) {
                std::cerr << "Reparenting not detected\n";
                _exit(EXIT_FAILURE);
            }

            std::cout << "New PPID: " << new_parent
                      << std::endl;

            // Keep child alive for inspection
            sleep(15);

            std::cout << "Orphan child finished"
                      << std::endl;

            _exit(EXIT_SUCCESS);
        }

        std::cout << "Original parent exiting: PID="
                  << original_parent << std::endl;

        _exit(EXIT_SUCCESS);
    }

    // Observer process
    int status = 0;
    pid_t result;

    do {
        result = waitpid(parent_pid, &status, 0);
    } while (result == -1 && errno == EINTR);

    if (result == -1 || !WIFEXITED(status) ||
        WEXITSTATUS(status) != 0) {
        return EXIT_FAILURE;
    }

    std::cout << "Original parent reaped"
              << std::endl;

    // Keep SSH session alive during observation
    sleep(25);

    return EXIT_SUCCESS;
}

pid_t wait_child(pid_t pid, int& status, int options)
{
    pid_t result;

    do {
        result = waitpid(pid, &status, options);
    } while (result == -1 && errno == EINTR);

    return result;
}

int cleanup_child(pid_t pid)
{
    int status = 0;

    if (wait_child(pid, status, WNOHANG) == 0) {
        kill(pid, SIGKILL);
        wait_child(pid, status, 0);
    }

    return EXIT_FAILURE;
}

int run_control()
{
    const pid_t child_pid = fork();

    if (child_pid < 0) {
        std::perror("fork failed");
        return EXIT_FAILURE;
    }

    if (child_pid == 0) {

        while (true) {
            pause();
        }
    }

    int status = 0;

    // Stop child
    if (kill(child_pid, SIGSTOP) < 0 ||
        wait_child(child_pid, status, WUNTRACED) < 0 ||
        !WIFSTOPPED(status)) {

        return cleanup_child(child_pid);
    }

    std::cout << "Child stopped by signal: "
              << WSTOPSIG(status) << '\n';

    // Resume child
    if (kill(child_pid, SIGCONT) < 0 ||
        wait_child(child_pid, status, WCONTINUED) < 0 ||
        !WIFCONTINUED(status)) {

        return cleanup_child(child_pid);
    }

    std::cout << "Child resumed\n";

    // Terminate child
    if (kill(child_pid, SIGTERM) < 0 ||
        wait_child(child_pid, status, 0) < 0 ||
        !WIFSIGNALED(status)) {

        return cleanup_child(child_pid);
    }

    const int signal = WTERMSIG(status);

    std::cout << "Child terminated by signal: "
              << signal << '\n';

    return signal == SIGTERM
        ? EXIT_SUCCESS : EXIT_FAILURE;
}

volatile sig_atomic_t stop_signal = 0;

void handle_stop(int signum)
{
    stop_signal = signum;
}

volatile sig_atomic_t stop_signal = 0;

void handle_stop(int signum)
{
    stop_signal = signum;
}

int run_signal()
{
    struct sigaction action{};

    action.sa_handler = handle_stop;
    action.sa_flags = 0;

    sigemptyset(&action.sa_mask);

    if (sigaction(SIGTERM, &action, nullptr) < 0 ||
        sigaction(SIGINT, &action, nullptr) < 0) {

        std::perror("sigaction failed");
        return EXIT_FAILURE;
    }

    std::cout << "Process PID: " << getpid()
              << std::endl;

    while (stop_signal == 0) {

        std::cout << "Application working..."
                  << std::endl;

        sleep(1);
    }

    std::cout << "Signal received: "
              << stop_signal << '\n';

    std::cout << "Performing graceful shutdown\n";

    // Release application resources here.

    return EXIT_SUCCESS;
}

int run_sigchld()
{
    sigset_t signals;
    sigset_t old_mask;

    sigemptyset(&signals);
    sigaddset(&signals, SIGCHLD);

    if (sigprocmask(SIG_BLOCK, &signals, &old_mask) < 0) {
        std::perror("sigprocmask failed");
        return EXIT_FAILURE;
    }

    const pid_t child_pid = fork();

    if (child_pid < 0) {
        std::perror("fork failed");
        sigprocmask(SIG_SETMASK, &old_mask, nullptr);
        return EXIT_FAILURE;
    }

    if (child_pid == 0) {

        sigprocmask(SIG_SETMASK, &old_mask, nullptr);

        std::cout << "Child working..." << std::endl;

        sleep(3);

        _exit(42);
    }

    std::cout << "Parent waiting for SIGCHLD..."
              << std::endl;

    int status = 0;

    while (true) {

        siginfo_t info{};

        const int signal = sigwaitinfo(&signals, &info);

        if (signal < 0) {
            if (errno == EINTR) {
                continue;
            }

            std::perror("sigwaitinfo failed");
            sigprocmask(SIG_SETMASK, &old_mask, nullptr);
            return cleanup_child(child_pid);
        }

        std::cout << "Signal received: " << signal
                  << ", Reported PID: " << info.si_pid
                  << '\n';

        const pid_t result =
            wait_child(child_pid, status, WNOHANG);

        if (result > 0) {
            break;
        }

        if (result < 0) {
            std::perror("waitpid failed");
            sigprocmask(SIG_SETMASK, &old_mask, nullptr);
            return cleanup_child(child_pid);
        }
    }

    sigprocmask(SIG_SETMASK, &old_mask, nullptr);

    if (WIFEXITED(status)) {

        const int code = WEXITSTATUS(status);

        std::cout << "Child reaped. Exit code: "
                  << code << '\n';

        return code == 42 ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    return EXIT_FAILURE;
}

} // namespace

int main(int argc, char* argv[])
{
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " info|fork\n";
        return EXIT_FAILURE;
    }

    const std::string mode = argv[1];

    if (mode == "info") {
        return run_info();
    }

    if (mode == "fork") {
        return run_fork();
    }
    
    if (mode == "memory") {
        return run_memory();
    }

    if (mode == "fd") {
        return run_fd();
    }

    if (mode == "exec") {
        return run_exec("sleep");
    }

    if (mode == "execfail") {
        return run_exec("/nonexistent/lab08_program");
    }

    if (mode == "waitblock") {
        return run_wait(false);
    }

    if (mode == "waitnonblock") {
        return run_wait(true);
    }

    if (mode == "zombie") {
        return run_zombie();
    }

    if (mode == "orphan") {
        return run_orphan();
    }

    if (mode == "control") {
        return run_control();
    }

    if (mode == "signal") {
        return run_signal();
    }

    if (mode == "sigchld") {
        return run_sigchld();
    }

    std::cerr << "Invalid mode\n";
    return EXIT_FAILURE;
}

