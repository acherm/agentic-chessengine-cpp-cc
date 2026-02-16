#pragma once
#include "position.h"
#include "search.h"
#include <thread>
#include <pthread.h>

// Thread with configurable stack size (needed for deep search recursion)
class NativeThread {
public:
    NativeThread() : handle_(0), active_(false) {}
    ~NativeThread() { join(); }

    template<typename F>
    void start(F&& func, size_t stack_size = 8 * 1024 * 1024) {
        join();
        auto* f = new std::function<void()>(std::forward<F>(func));
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setstacksize(&attr, stack_size);
        pthread_create(&handle_, &attr, &NativeThread::run, f);
        pthread_attr_destroy(&attr);
        active_ = true;
    }

    void join() {
        if (active_) {
            pthread_join(handle_, nullptr);
            active_ = false;
        }
    }

    bool joinable() const { return active_; }

private:
    static void* run(void* arg) {
        auto* f = static_cast<std::function<void()>*>(arg);
        (*f)();
        delete f;
        return nullptr;
    }

    pthread_t handle_;
    bool active_;
};

class UCI {
public:
    ~UCI();
    void loop();

private:
    void cmd_uci();
    void cmd_isready();
    void cmd_setoption(const std::string& line);
    void cmd_ucinewgame();
    void cmd_position(const std::string& line);
    void cmd_go(const std::string& line);
    void cmd_stop();
    void cmd_perft(int depth);
    void wait_for_search();

    Position pos_;
    Search search_;
    NativeThread search_thread_;
};
