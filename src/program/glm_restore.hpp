// src/program/glm_restore.hpp - the disk read of a restore, off the serve thread (QFN's restore path
// ported).
//
// A saved conversation (a slot's file) is read back whole on the serve thread today, inside the request
// that continues it (src/program/generate.cpp's slot_take -> Glm5Model::slot_load(path)): every other
// conversation waits for the read, and a 100K-token conversation's state is GB-scale, so the read is its
// seconds (the a4 audit's S3.1, Dropped work item 3).  QFN does not: its admission's restore runs on a
// thread of its own while the batch loop
// goes on (engines/qfn/src/program/generate.cpp:19123-19172 - "the slot's state to `resume` (its
// checkpoint or zero) and its drafter, on a thread: a restore waits for the devices, which may be reading
// another admission's piece"), its session preloader reads the saved conversations' files into RAM ahead
// of the restore (engines/qfn/src/core/session_dir.cpp:531-563, preload_loop), and q36 - the Qwen4 path
// on this engine family - reads a saved conversation back from disk "on a thread of its own while the
// decode windows of the slots go on: only the request that wants it waits.  The bytes land in host RAM;
// the caller loads them into the session (load_snap) - the same bytes the read on this thread gave, the
// same state" (engines/qfn/src/qwen35/q36_engine.cu's fetch_beside; the same shape as qwen4-metal's
// worker read-back, 5b1b0d9ad).
//
// This is that worker for the GLM engine (src/program/generate.cpp).  Pool posts a file's read and
// returns at once; its one thread lands the bytes in host RAM; slot_take hands them to Glm5Model::slot_load
// - the model's own RAM overload, the exact bytes the file version reads (a slot of another layer split, which
// the RAM overload's exact check rejects, falls back to the file overload's ANY_SPLIT path - generate.cpp's
// slot_load_file) - so the state's copy into the model stays on the serve thread (it writes the bound context's
// rows and must not run beside another conversation's decode), and the bytes it gets are the same bytes the
// read here gave, so the state is the same state.
//
// Host-only on purpose - the reads are plain file reads, and the worker's read is handed in as a function
// (as mm3's park worker hands in its copies, mm3_park.hpp) - so the pool's rules (posted, landed, reaped;
// a wait names one read, not the queue behind it; the read runs on the worker's thread and not the
// caller's) are testable without a GPU or a model: tests/glm_restore_test.cpp.
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <fstream>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace maya::program::restore {

/// One file's read: its path, its bytes in host RAM once `ok`, and how it went.
struct Fetch {
    std::string path;
    std::vector<uint8_t> bytes;
    std::string err;
    bool ok = false;
    double secs = 0.0;
    std::atomic<bool> done{false};   // (set by the worker's thread when the read has landed)
};

/// The file's bytes in RAM, read whole - the read slot_take's Glm5Model::slot_load(path) did inline.
inline bool read_file(const std::string& path, std::vector<uint8_t>& out, std::string& err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        err = "cannot read " + path;
        return false;
    }
    f.seekg(0, std::ios::end);
    const std::streamoff n = f.tellg();
    f.seekg(0, std::ios::beg);
    if (n <= 0) {
        err = path + " is empty";
        return false;
    }
    out.resize((size_t) n);
    if (!f.read((char*) out.data(), n)) {
        err = "reading " + path + " failed";
        return false;
    }
    return true;
}

/// The engine's restore worker: one thread, the reads in the order they were posted.  post() queues a
/// file's read and returns at once (the serve loop goes on); the worker lands its bytes and sets `done`
/// (and the notify, when one is set); wait() holds until one named read has landed (the request waits for
/// its own, and for nothing behind it); find() names the read in flight for a path (so a second requester
/// of the same file waits for it instead of posting a second read); reap() takes the landed reads out for
/// the caller to apply; wait_any() is the serve loop's wait while every request waits for its own read;
/// flush() waits for everything posted to land (the engine's end).  The destructor drains first, then
/// joins - a read asked for is a read that lands.
class Pool {
public:
    /// called on the worker's thread the moment a read lands, before reap() can show it: the engine may
    /// post its own wake from it.  Cleared at the engine's end, before what it wakes is done with.
    void set_notify(std::function<void()> n) {
        std::lock_guard<std::mutex> lk(mu_);
        notify_ = std::move(n);
    }
    /// the read the worker runs (read_file by default): handed in as a function so a test can pin that
    /// the read runs on the worker's thread and not the caller's, as mm3's park worker hands in its copies.
    void set_reader(std::function<bool(const std::string&, std::vector<uint8_t>&, std::string&)> r) {
        std::lock_guard<std::mutex> lk(mu_);
        reader_ = std::move(r);
    }
    Pool() = default;
    ~Pool() {
        flush();
        {
            std::lock_guard<std::mutex> lk(mu_);
            stopped_ = true;
        }
        cv_.notify_all();
        if (th_.joinable()) th_.join();
    }
    Pool(const Pool&) = delete;
    Pool& operator=(const Pool&) = delete;

    /// a file's read, queued: returns at once, its Fetch's bytes on the worker's thread.  After the
    /// engine's end (the destructor's stop) nothing is queued - a read asked for there is refused rather
    /// than waited for forever (the engine is ending; no request is waiting on it).
    std::shared_ptr<Fetch> post(const std::string& path) {
        auto f = std::make_shared<Fetch>();
        f->path = path;
        {
            std::lock_guard<std::mutex> lk(mu_);
            if (stopped_) {
                f->err = "the read was not asked for: the engine is ending";
                f->done.store(true, std::memory_order_release);
                return f;
            }
            q_.push_back(f);
            live_.push_back(f);
            if (!th_.joinable()) th_ = std::thread([this] { run(); });
            cv_.notify_all();   // (a worker already waiting for jobs must see this one - as mm3's park
                                //  worker's post does: the queue and the wake go together)
        }
        return f;
    }
    /// a path's read posted and not yet reaped (one that has landed but not been reaped counts: the
    /// request waiting for it waits for the reap, and a second post would read the file twice).
    bool in_flight(const std::string& path) const { return find(path) != nullptr; }
    /// the read in flight for a path (null: none) - a second requester of the same file waits for it.
    std::shared_ptr<Fetch> find(const std::string& path) const {
        std::lock_guard<std::mutex> lk(mu_);
        for (const auto& f : live_)
            if (f->path == path) return f;
        return nullptr;
    }
    static bool done(const std::shared_ptr<Fetch>& f) { return f->done.load(std::memory_order_acquire); }
    /// until that one read has landed - the request waits for its own, and for nothing behind it.
    void wait(const std::shared_ptr<Fetch>& f) {
        std::unique_lock<std::mutex> lk(mu_);
        cv_.wait(lk, [&] { return f->done.load(std::memory_order_acquire); });
    }
    /// the serve loop's wait while every request it holds waits for its own read: until any posted read
    /// has landed, or `ms` milliseconds pass (the loop re-polls its input at the latest - a STOP or a QUIT
    /// is never held past the timeout by a read).  True: a read landed.
    bool wait_any(int ms) {
        std::unique_lock<std::mutex> lk(mu_);
        const bool landed = cv_.wait_for(lk, std::chrono::milliseconds(ms), [&] {
            for (const auto& f : live_)
                if (f->done.load(std::memory_order_acquire)) return true;
            return false;
        });
        return landed;
    }
    /// the landed reads, out of the queue: the caller applies their bytes (by the slot's file, until the
    /// request loads them) and drops the failed ones' slots, as load()'s failure path drops them.
    std::vector<std::shared_ptr<Fetch>> reap() {
        std::lock_guard<std::mutex> lk(mu_);
        std::vector<std::shared_ptr<Fetch>> out;
        for (auto it = live_.begin(); it != live_.end();) {
            if ((*it)->done.load(std::memory_order_acquire)) {
                out.push_back(*it);
                it = live_.erase(it);
            } else
                ++it;
        }
        return out;
    }
    size_t queued() const {
        std::lock_guard<std::mutex> lk(mu_);
        return q_.size() + live_.size();
    }
    /// until nothing is queued or running (the engine's end: every read asked for has landed)
    void flush() {
        std::unique_lock<std::mutex> lk(mu_);
        cv_.wait(lk, [&] { return q_.empty() && !busy_; });
    }

private:
    void run() {
        for (;;) {
            std::shared_ptr<Fetch> f;
            std::function<void()> note;
            std::function<bool(const std::string&, std::vector<uint8_t>&, std::string&)> read;
            {
                std::unique_lock<std::mutex> lk(mu_);
                cv_.wait(lk, [&] { return stopped_ || !q_.empty(); });
                if (q_.empty()) return;   // (stopped and drained)
                f = q_.front();
                q_.pop_front();
                busy_ = true;
                note = notify_;
                read = reader_;
            }
            const auto t0 = std::chrono::steady_clock::now();
            f->ok = read(f->path, f->bytes, f->err);
            f->secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            f->done.store(true, std::memory_order_release);
            {
                std::lock_guard<std::mutex> lk(mu_);
                busy_ = false;
            }
            cv_.notify_all();
            if (note) note();
        }
    }

    mutable std::mutex mu_;
    std::condition_variable cv_;
    std::deque<std::shared_ptr<Fetch>> q_, live_;
    std::function<void()> notify_;
    std::function<bool(const std::string&, std::vector<uint8_t>&, std::string&)> reader_ = read_file;
    std::thread th_;
    bool stopped_ = false, busy_ = false;
};

}  // namespace maya::program::restore