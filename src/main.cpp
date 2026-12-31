#include "macro.hpp"
#include "ui.hpp"

#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/loader/SettingV3.hpp>

using namespace geode::prelude;

namespace {

int currentFrame(PlayLayer* layer) {
    if (!layer)
        return 0;
    auto time = layer->m_gameState.m_levelTime;
    return std::max(0, static_cast<int>(time * luma::Macro::TickRate + 0.0001f));
}

void notify(std::string const& message, NotificationIcon icon = NotificationIcon::Info) {
    Notification::create(message, icon)->show();
}

void onMenu(Keybind const&, bool down, bool repeat, double) {
    if (down && !repeat)
        luma::ui::toggle();
}

void onRecord(Keybind const&, bool down, bool repeat, double) {
    if (!down || repeat)
        return;
    auto& engine = luma::Engine::get();
    if (engine.state() == luma::State::Recording) {
        auto result = engine.finishRecording();
        if (result.isOk())
            notify("Luma: macro saved", NotificationIcon::Success);
        else
            notify("Luma: " + result.unwrapErr(), NotificationIcon::Warning);
    } else if (engine.beginRecording()) {
        notify("Luma: recording started from the beginning", NotificationIcon::Success);
    } else {
        notify("Luma: open a level first", NotificationIcon::Warning);
    }
}

void onPlayback(Keybind const&, bool down, bool repeat, double) {
    if (!down || repeat)
        return;
    auto& engine = luma::Engine::get();
    if (engine.state() == luma::State::Playing) {
        engine.stop();
        notify("Luma: playback disabled");
    } else if (engine.beginPlayback()) {
        notify("Luma: playback enabled; repeats on every attempt", NotificationIcon::Success);
    } else {
        notify("Luma: load a macro and open a level first", NotificationIcon::Warning);
    }
}

void onStop(Keybind const&, bool down, bool repeat, double) {
    if (!down || repeat)
        return;
    auto& engine = luma::Engine::get();
    if (engine.state() == luma::State::Recording) {
        auto result = engine.finishRecording();
        notify(result.isOk() ? "Luma: macro saved" : "Luma: nothing to save",
               result.isOk() ? NotificationIcon::Success : NotificationIcon::Warning);
    } else {
        engine.stop();
        notify("Luma: stopped");
    }
}

void onReload(Keybind const&, bool down, bool repeat, double) {
    if (!down || repeat)
        return;
    auto result = luma::Macro::load(luma::macroPath());
    if (result.isOk()) {
        auto& engine = luma::Engine::get();
        engine.stop();
        engine.macro() = std::move(result).unwrap();
        notify("Luma: macro loaded", NotificationIcon::Success);
    } else {
        notify("Luma: failed to load last.luma", NotificationIcon::Error);
    }
}

} // namespace

$execute {
    listenForKeybindSettingPresses("menu", &onMenu);
    listenForKeybindSettingPresses("record", &onRecord);
    listenForKeybindSettingPresses("play", &onPlayback);
    listenForKeybindSettingPresses("stop", &onStop);
    listenForKeybindSettingPresses("reload", &onReload);
}

class $modify(LumaBaseGameLayer, GJBaseGameLayer) {
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
        auto* pl = PlayLayer::get();
        if (!pl)
            return;
        auto& engine = luma::Engine::get();
        if (engine.state() == luma::State::Playing)
            engine.playbackFrame(currentFrame(pl), this);
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        auto& engine = luma::Engine::get();
        if (engine.state() == luma::State::Playing && !engine.isInjecting())
            return;

        GJBaseGameLayer::handleButton(down, button, isPlayer1);

        if (engine.state() == luma::State::Recording && !engine.isInjecting()) {
            auto* pl = PlayLayer::get();
            auto* player = pl ? (isPlayer1 ? pl->m_player1 : pl->m_player2) : nullptr;
            if (player && !player->m_isDead) {
                int frame = currentFrame(pl);
                engine.record(frame, button, !isPlayer1, down);
            }
        }
    }
};

class $modify(LumaPlayLayer, PlayLayer) {
    void resetLevel() {
        PlayLayer::resetLevel();
        luma::Engine::get().resetForAttempt();
    }

    void levelComplete() {
        auto& engine = luma::Engine::get();
        if (engine.state() == luma::State::Recording)
            (void)engine.finishRecording();
        else if (engine.state() == luma::State::Playing)
            engine.finishAttempt();
        PlayLayer::levelComplete();
    }

    void onQuit() {
        auto& engine = luma::Engine::get();
        if (engine.state() == luma::State::Recording)
            (void)engine.finishRecording();
        else if (engine.state() == luma::State::Playing)
            engine.prepareForNextLevel();
        PlayLayer::onQuit();
    }
};
