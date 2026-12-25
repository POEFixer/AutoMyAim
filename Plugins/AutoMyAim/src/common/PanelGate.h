// PanelGate.h - timing of the "an item panel is open" check, shared by Auto My Aim
// and Pick My Loot (the two copies are identical). No host calls here, so the tests
// run it alone; the plugin's worker thread does the calls.
//
// The host publishes its inventory list (and with it whether each item grid is
// drawn) only when someone requests a scan, and scans on its own worker a little
// later: the gate requests a scan, reads the listing one host cycle later, and
// repeats. A listing never read or older than kStaleMs counts as "open": clicking
// or moving the cursor over an open stash or vendor window does real damage,
// pausing a moment longer does not.
#pragma once

#include <atomic>
#include <cstdint>

namespace PfGates {

// Age of a time stamp the OTHER thread made (a heartbeat, a published frame).
// It may be newer than this thread's own clock reading, taken a moment before:
// that is age 0, never "ages ago" (the bare difference would wrap).
inline uint64_t AgeMs(uint64_t stampMs, uint64_t nowMs) { return nowMs > stampMs ? nowMs - stampMs : 0; }

class PanelGate {
public:
    // Scan cadence while the plugin acts (picking / aiming) and while it only
    // waits for its key (so the first press already has a fresh answer).
    static constexpr uint64_t kActiveIntervalMs = 200;
    static constexpr uint64_t kIdleIntervalMs = 350;
    // Read this long after requesting: reading at once returns the PREVIOUS scan.
    static constexpr uint64_t kReadDelayMs = 60;
    // A listing read longer ago than this is not trusted. The time is the
    // plugin's read, not the host's scan: the host drops scan requests while its
    // own automation runs, so the plugins drop this gate for that long.
    static constexpr uint64_t kStaleMs = 600;

    enum class Step { Wait, RequestScan, ReadListing };

    Step Next(uint64_t nowMs, bool active) const {
        if (m_pending) return nowMs - m_requestAt >= kReadDelayMs ? Step::ReadListing : Step::Wait;
        const uint64_t interval = active ? kActiveIntervalMs : kIdleIntervalMs;
        if (m_requestAt == 0 || nowMs - m_requestAt >= interval) return Step::RequestScan;
        return Step::Wait;
    }

    void OnRequested(uint64_t nowMs) {
        m_pending = true;
        m_requestAt = nowMs;
    }

    void OnRead(uint64_t nowMs, bool open) {
        m_pending = false;
        m_open = open;
        m_readAt = nowMs;
    }

    void Reset() { *this = PanelGate{}; }

    bool Pending() const { return m_pending; }
    bool LastOpen() const { return m_open; }
    uint64_t LastReadAt() const { return m_readAt; }

    // The fail-safe verdict for a listing read at readAtMs (0 = never).
    static bool Verdict(bool open, uint64_t readAtMs, uint64_t nowMs) {
        if (open || readAtMs == 0) return true;
        return nowMs > readAtMs && nowMs - readAtMs > kStaleMs;
    }

private:
    bool m_pending = false;
    bool m_open = false;
    uint64_t m_requestAt = 0;
    uint64_t m_readAt = 0;
};

// The worker's last listing for the render thread. Its time and its answer
// share one atomic word, so a reader never pairs the time of one listing with
// the answer of another.
class PanelReading {
public:
    enum class State { NotRead, Open, Closed };  // NotRead: never read, dropped or too old

    void Store(bool open, uint64_t readAtMs) {
        m_word.store((readAtMs << 1) | (open ? 1u : 0u), std::memory_order_release);
    }
    void Forget() { m_word.store(0, std::memory_order_release); }

    State Get(uint64_t nowMs) const {
        const uint64_t word = m_word.load(std::memory_order_acquire);
        if ((word & 1) != 0) return State::Open;
        return PanelGate::Verdict(false, word >> 1, nowMs) ? State::NotRead : State::Closed;
    }
    // Fail safe: anything but a fresh "closed" counts as open.
    bool CountsAsOpen(uint64_t nowMs) const { return Get(nowMs) != State::Closed; }

private:
    std::atomic<uint64_t> m_word{0};
};

}  // namespace PfGates
