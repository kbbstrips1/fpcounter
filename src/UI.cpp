#include "UI.hpp"
#include <Geode/ui/ScrollLayer.hpp>
#include <algorithm>

using namespace geode::prelude;

static std::string difficulty(int w) {
    return w <= 1 ? "EXTREME" : w <= 2 ? "VERY HARD" : w <= 4 ? "HARD" : w <= 8 ? "MEDIUM" : "EASY";
}

class Panel : public Popup {
    bool init() override {
        if (!Popup::init(380.f, 270.f)) return false;
        auto pl = PlayLayer::get();
        if (!pl) return false;
        this->setTitle("FramePerfect Counter");

        int perfect = 0, hard = 0, tightest = 99;
        for (auto& w : g_solver.windows) {
            perfect += w.size() <= 1;
            hard += w.size() <= 4;
            tightest = std::min(tightest, w.size());
        }
        bool solved = g_solver.status.starts_with("Solved");
        auto text = fmt::format(
            "{}  ({:.1f}%)\nStatus: {}\nRuns: {}   Best: {:.1f}%\nFrame-perfects: {}   Hard inputs: {}\nDifficulty: {}   Route: {}\n{}",
            std::string(pl->m_level->m_levelName), pl->getCurrentPercent(), g_solver.status,
            g_solver.runs, g_solver.best, perfect, hard,
            g_solver.windows.empty() ? "unknown" : difficulty(tightest),
            solved ? "verified" : "none", g_solver.report);
        auto info = CCLabelBMFont::create(text.c_str(), "chatFont.fnt");
        info->setAlignment(kCCTextAlignmentCenter);
        info->limitLabelWidth(350.f, .75f, .2f);
        m_mainLayer->addChildAtPosition(info, Anchor::Center, {0, 55});

        // Scrollable list of inputs with a window of 4 ticks or less.
        auto scroll = ScrollLayer::create({300.f, 85.f});
        float height = std::max(85.f, hard * 24.f);
        scroll->m_contentLayer->setContentSize({300.f, height});
        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        scroll->m_contentLayer->addChild(menu);
        int n = 0, row = 0;
        for (auto w : g_solver.windows) {
            if (w.size() > 4) continue;
            auto name = w.size() <= 1 ? fmt::format("FRAME PERFECT #{}", ++n) : std::string("Tight input");
            auto line = fmt::format("{} - {:.1f}% - {} tick(s)", name, w.percent, w.size());
            auto item = CCMenuItemExt::createSpriteExtra(
                ButtonSprite::create(line.c_str(), "bigFont.fnt", "GJ_button_04.png", .6f),
                [w, name](auto) {
                    auto detail = fmt::format(
                        "At: {:.1f}%\nInput: {}\nEarliest tick: {}\nLatest tick: {}\nWindow: {} tick(s) at 240 TPS\nDifficulty: {}",
                        w.percent, w.press ? "press" : "release", w.tick - w.early, w.tick + w.late,
                        w.size(), difficulty(w.size()));
                    FLAlertLayer::create(name.c_str(), detail, "OK")->show();
                });
            item->setScale(.65f);
            item->setPosition({150.f, height - 12.f - 24.f * row++});
            menu->addChild(item);
        }
        scroll->moveToTop();
        m_mainLayer->addChildAtPosition(scroll, Anchor::Center, {-150, -77});

        auto buttons = CCMenu::create();
        auto add = [&](char const* label, char const* bg, auto fn) {
            buttons->addChild(CCMenuItemExt::createSpriteExtra(
                ButtonSprite::create(label, "goldFont.fnt", bg, .7f), fn));
        };
        add("ANALYZE LEVEL", "GJ_button_01.png", [this](auto) {
            this->onClose(nullptr);
            beginAnalysis();
        });
        add("CANCEL", "GJ_button_06.png", [this](auto) {
            if (g_solver.running()) endAnalysis();
            this->onClose(nullptr);
        });
        buttons->setContentSize({340.f, 30.f});
        buttons->setLayout(RowLayout::create()->setGap(12.f));
        m_mainLayer->addChildAtPosition(buttons, Anchor::Bottom, {0, 22});
        return true;
    }
public:
    static Panel* create() {
        auto ret = new Panel();
        if (ret->init()) { ret->autorelease(); return ret; }
        delete ret;
        return nullptr;
    }
};

void showPanel() { if (auto p = Panel::create()) p->show(); }
