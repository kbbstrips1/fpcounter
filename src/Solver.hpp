#pragma once
#include <string>
#include <vector>

// Pure search logic, no game calls. Time unit: physics ticks (240 per second).
// An input list holds toggle ticks: even index = press, odd index = release.
struct Window { int tick, early, late; bool press, capped; float percent; int size() const { return early + late + 1; } };

struct Solver {
    enum class Phase { Idle, Search, Verify, Measure, Done };
    Phase phase = Phase::Idle;
    std::vector<int> inputs, route;
    std::vector<Window> windows;
    std::vector<float> percentAt;
    std::string status = "Not analyzed";
    std::string report;
    float best = 0;
    int runs = 0;

    bool running() const { return phase != Phase::Idle && phase != Phase::Done; }
    void start();
    void cancel();
    void finishRun(int endTick, bool won);

private:
    struct Node { int death; int candidate; };
    std::vector<Node> m_stack;
    size_t m_edge = 0;
    int m_dir = -1, m_shift = 1;
    bool nextCandidate();
    bool nextShift();
    void done(std::string text);
};
