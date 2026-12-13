#include "Solver.hpp"
#include <algorithm>

static constexpr int HOLDS[] = {2, 24, 60, 120};
static constexpr int LOOKBACK = 90, MAX_SHIFT = 12, SURVIVE = 480, MAX_RUNS = 20000;

void Solver::start() {
    auto keep = report;
    *this = Solver();
    report = keep;
    phase = Phase::Search;
    status = "Searching";
}

void Solver::cancel() { if (running()) done("Cancelled"); }

void Solver::done(std::string text) { phase = Phase::Done; status = std::move(text); }

// Depth-first search: each level of the stack adds one press/release pair before a death.
bool Solver::nextCandidate() {
    while (!m_stack.empty()) {
        auto& node = m_stack.back();
        size_t prefix = (m_stack.size() - 1) * 2;
        inputs.resize(prefix);
        int last = prefix ? inputs.back() : 0;
        while (node.candidate < LOOKBACK * 4) {
            int c = node.candidate++;
            int press = node.death - (c / 4 + 1);
            if (press <= last) continue;
            inputs.push_back(press);
            inputs.push_back(press + HOLDS[c % 4]);
            return true;
        }
        m_stack.pop_back();
    }
    return false;
}

bool Solver::nextShift() {
    while (m_edge < route.size()) {
        inputs = route;
        int t = route[m_edge] + m_dir * m_shift;
        int lo = m_edge ? route[m_edge - 1] : 0;
        bool ordered = t > lo && (m_edge + 1 == route.size() || t < route[m_edge + 1]);
        if (ordered && m_shift <= MAX_SHIFT) {
            inputs[m_edge] = t;
            return true;
        }
        if (m_shift > MAX_SHIFT) windows.back().capped = true;
        m_shift = 1;
        if (m_dir < 0) m_dir = 1;
        else {
            m_dir = -1;
            if (++m_edge < route.size())
                windows.push_back({route[m_edge], 0, 0, m_edge % 2 == 0, false,
                    percentAt[std::min<size_t>(route[m_edge], percentAt.size() - 1)]});
        }
    }
    return false;
}

void Solver::finishRun(int endTick, bool won) {
    ++runs;
    if (phase == Phase::Search) {
        if (won) {
            // Drop inputs scheduled after the level already ended.
            while (!inputs.empty() && inputs.back() >= endTick) inputs.pop_back();
            route = inputs;
            phase = Phase::Verify;
            status = "Verifying route";
            return;
        }
        if (runs >= MAX_RUNS) return done("Failed: attempt limit reached");
        if (m_stack.empty() || endTick > m_stack.back().death + 6) m_stack.push_back({endTick, 0});
        if (!nextCandidate()) done("Failed: no route found");
        return;
    }
    if (phase == Phase::Verify) {
        if (!won) return done("Unverified: replay desynced");
        if (route.empty()) return done("Solved: no input needed");
        phase = Phase::Measure;
        status = "Measuring windows";
        windows.push_back({route[0], 0, 0, true, false, percentAt[std::min<size_t>(route[0], percentAt.size() - 1)]});
        if (!nextShift()) done("Solved and verified");
        return;
    }
    if (phase == Phase::Measure) {
        if (won || endTick > route[m_edge] + SURVIVE) {
            (m_dir < 0 ? windows.back().early : windows.back().late)++;
            ++m_shift;
        } else {
            // A failed shift ends this direction without marking it capped.
            m_shift = 1;
            if (m_dir < 0) m_dir = 1;
            else {
                m_dir = -1;
                if (++m_edge < route.size())
                    windows.push_back({route[m_edge], 0, 0, m_edge % 2 == 0, false,
                        percentAt[std::min<size_t>(route[m_edge], percentAt.size() - 1)]});
            }
        }
        if (!nextShift()) done("Solved and verified");
    }
}
