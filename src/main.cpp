#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <chrono>
#include <fstream>
#include "UI.hpp"

using namespace geode::prelude;

Solver g_solver;
static int s_tick = 0;
static bool s_dead, s_won, s_injecting, s_wasTest;

// Counts objects so the panel can say what the level contains.
static bool analyzeLevel(PlayLayer* pl) {
    int orbs = 0, pads = 0, portals = 0, movers = 0, random = 0, dual = 0;
    for (auto obj : CCArrayExt<GameObject*>(pl->m_objects)) {
        switch (obj->m_objectID) {
            case 36: case 84: case 141: case 1022: case 1330: case 1333: case 1594: case 1704: case 1751: ++orbs; break;
            case 35: case 67: case 140: case 1332: ++pads; break;
            case 10: case 11: case 12: case 13: case 47: case 111: case 200: case 201: case 202: case 203:
            case 660: case 745: case 1331: case 1334: case 1933: case 2926: ++portals; break;
            case 286: ++dual; break;
            case 901: ++movers; break;
            case 1912: case 2068: ++random; break;
        }
    }
    g_solver.report = fmt::format("Orbs {}  Pads {}  Portals {}  Move triggers {}  Dual {}{}",
        orbs, pads, portals, movers, dual, random ? "\nWARNING: random triggers, results may desync" : "");
    log::info("Analysis: {}", g_solver.report);
    if (pl->m_level->isPlatformer()) g_solver.status = "Unsupported: platformer";
    else if (pl->m_levelSettings->m_twoPlayerMode) g_solver.status = "Unsupported: 2-player";
    else if (pl->m_isPracticeMode) g_solver.status = "Exit practice mode first";
    else return true;
    return false;
}

static void restartRun(PlayLayer* pl) {
    s_injecting = true;
    pl->handleButton(false, 1, true);
    pl->resetLevel();
    s_injecting = false;
    s_tick = 0;
    s_dead = s_won = false;
}

static void resumeGame() {
    if (auto pause = CCScene::get()->getChildByType<PauseLayer>(0)) pause->onResume(nullptr);
}

void beginAnalysis() {
    auto pl = PlayLayer::get();
    if (!pl || g_solver.running()) return;
    if (!analyzeLevel(pl)) return showPanel();
    g_solver.start();
    s_wasTest = pl->m_isTestMode;
    pl->m_isTestMode = true; // keep solver runs out of saved stats
    resumeGame();
    restartRun(pl);
}

void endAnalysis() {
    auto pl = PlayLayer::get();
    g_solver.cancel();
    if (!pl) return;
    restartRun(pl);
    pl->m_isTestMode = s_wasTest;
    if (auto hud = pl->getChildByID("hud"_spr)) hud->removeFromParent();
}

class $modify(PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        auto button = CCMenuItemExt::createSpriteExtra(
            ButtonSprite::create("FRAMEPERFECT COUNTER", "goldFont.fnt", "GJ_button_01.png", .6f),
            [](auto) { showPanel(); });
        auto menu = CCMenu::createWithItem(button);
        menu->setPosition({CCDirector::get()->getWinSize().width / 2, 16.f});
        menu->setScale(.75f);
        menu->ignoreAnchorPointForPosition(false);
        this->addChild(menu, 10);
    }
};

class $modify(GJBaseGameLayer) {
    void handleButton(bool down, int button, bool player1) {
        if (g_solver.running() && !s_injecting) return;
        GJBaseGameLayer::handleButton(down, button, player1);
    }

    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        if (g_solver.running() && !isHalfTick) {
            ++s_tick;
            auto& in = g_solver.inputs;
            for (size_t i = 0; i < in.size(); ++i) {
                if (in[i] != s_tick) continue;
                s_injecting = true;
                this->handleButton(i % 2 == 0, 1, true);
                s_injecting = false;
            }
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
    }

    // Runs as many simulation ticks as fit into about 10 ms per rendered frame.
    void update(float dt) {
        auto pl = PlayLayer::get();
        if (!pl || static_cast<GJBaseGameLayer*>(pl) != this || !g_solver.running())
            return GJBaseGameLayer::update(dt);

        using Clock = std::chrono::steady_clock;
        auto until = Clock::now() + std::chrono::milliseconds(10);
        while (g_solver.running() && Clock::now() < until) {
            GJBaseGameLayer::update(1.f / 240.f);
            float percent = pl->getCurrentPercent();
            g_solver.best = std::max(g_solver.best, percent);
            if (g_solver.phase == Solver::Phase::Search) {
                auto& at = g_solver.percentAt;
                at.resize(s_tick + 1, percent);
                at[s_tick] = percent;
            }
            if (s_dead || s_won || s_tick > 240 * 600) {
                g_solver.finishRun(s_tick, s_won);
                restartRun(pl);
            }
        }

        auto hud = static_cast<CCLabelBMFont*>(pl->getChildByID("hud"_spr));
        if (!hud) {
            hud = CCLabelBMFont::create("", "bigFont.fnt");
            hud->setID("hud"_spr);
            hud->setPosition(CCDirector::get()->getWinSize() / 2 + CCSize{0, 110});
            pl->addChild(hud, 1000);
        }
        hud->setString(fmt::format("{}  run {}  best {:.1f}%  (pause to cancel)",
            g_solver.status, g_solver.runs, g_solver.best).c_str());
        hud->limitLabelWidth(400.f, .5f, .2f);

        if (!g_solver.running()) {
            std::ofstream file(Mod::get()->getSaveDir() / fmt::format("route-{}.txt", pl->m_level->m_levelID.value()));
            for (size_t i = 0; i < g_solver.route.size(); ++i)
                file << g_solver.route[i] << (i % 2 ? " release\n" : " press\n");
            log::info("{} after {} runs", g_solver.status, g_solver.runs);
            queueInMainThread([] {
                auto pl = PlayLayer::get();
                if (!pl) return;
                endAnalysis();
                pl->pauseGame(false);
                showPanel();
            });
        }
    }
};

class $modify(PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        g_solver = Solver();
        return PlayLayer::init(level, useReplay, dontCreateObjects);
    }

    // Deaths and completions during solving are recorded, never applied.
    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (!g_solver.running()) return PlayLayer::destroyPlayer(player, object);
        if (object != m_anticheatSpike) s_dead = true;
    }

    void levelComplete() {
        if (!g_solver.running()) return PlayLayer::levelComplete();
        s_won = true;
    }

    void onQuit() {
        g_solver = Solver();
        PlayLayer::onQuit();
    }
};
