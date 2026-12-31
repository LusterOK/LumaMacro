#include "macro.hpp"

#include <algorithm>
#include <sstream>

#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

namespace luma {

void Macro::clear() {
    m_events.clear();
}

void Macro::add(InputEvent event) {
    auto it = std::upper_bound(
        m_events.begin(), m_events.end(), event.frame,
        [](std::uint32_t frame, InputEvent const& item) { return frame < item.frame; }
    );
    m_events.insert(it, event);
}

geode::Result<> Macro::save(std::filesystem::path const& path) const {
    std::ostringstream out;
    out << "LUMA " << FormatVersion << '\n';
    out << "TICKRATE " << TickRate << '\n';
    out << "EVENTS " << m_events.size() << '\n';
    for (auto const& event : m_events) {
        out << event.frame << ' '
            << (event.player == Player::P1 ? "P1" : "P2") << ' '
            << (event.down ? "DOWN" : "UP") << ' '
            << static_cast<unsigned>(event.button) << '\n';
    }
    return utils::file::writeStringSafe(path, out.str());
}

geode::Result<Macro> Macro::load(std::filesystem::path const& path) {
    GEODE_UNWRAP_INTO(auto text, utils::file::readString(path));
    std::istringstream in(text);
    std::string tag;
    unsigned version = 0;
    unsigned tickRate = 0;
    std::size_t count = 0;

    if (!(in >> tag >> version) || tag != "LUMA" || version != FormatVersion)
        return Err("Unsupported or invalid LUMA header");
    if (!(in >> tag >> tickRate) || tag != "TICKRATE" || tickRate != TickRate)
        return Err("Unsupported LUMA tick rate");
    if (!(in >> tag >> count) || tag != "EVENTS" || count > 10'000'000)
        return Err("Invalid LUMA event count");

    Macro result;
    result.m_events.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        InputEvent event;
        std::string player;
        std::string action;
        unsigned button = 0;
        if (!(in >> event.frame >> player >> action >> button))
            return Err("Unexpected end of LUMA event list");
        if ((player != "P1" && player != "P2") ||
            (action != "DOWN" && action != "UP") ||
            button < 1 || button > 3)
            return Err("Invalid LUMA input event");
        event.player = player == "P1" ? Player::P1 : Player::P2;
        event.down = action == "DOWN";
        event.button = static_cast<std::uint8_t>(button);
        if (!result.m_events.empty() && event.frame < result.m_events.back().frame)
            return Err("LUMA events are not frame-sorted");
        result.m_events.push_back(event);
    }
    std::string trailing;
    if (in >> trailing)
        return Err("Unexpected trailing data in LUMA file");
    return Ok(std::move(result));
}

std::filesystem::path macroPath() {
    auto dir = Mod::get()->getSaveDir() / "macros";
    (void)utils::file::createDirectoryAll(dir);
    return dir / "last.luma";
}

Engine& Engine::get() {
    static Engine instance;
    return instance;
}

bool Engine::beginRecording() {
    auto* pl = PlayLayer::get();
    if (!pl || m_state == State::Recording)
        return false;

    stop();
    // Start from a clean attempt so recorded frame numbers are relative to 0.
    pl->resetLevel();

    m_macro.clear();
    m_nextEvent = 0;
    m_playbackWaiting = false;
    m_state = State::Recording;
    return true;
}

geode::Result<> Engine::finishRecording() {
    if (m_state != State::Recording)
        return Err("No recording is active");
    m_state = State::Idle;
    if (m_macro.empty())
        return Err("No input events were recorded");
    return m_macro.save(macroPath());
}

bool Engine::beginPlayback() {
    auto* pl = PlayLayer::get();
    if (!pl || m_macro.empty() || m_state == State::Recording)
        return false;

    stop();
    // The macro is frame-relative: restart before enabling it, never try to
    // catch up by injecting all earlier events at the current position.
    pl->resetLevel();

    m_nextEvent = 0;
    m_playbackWaiting = false;
    m_state = State::Playing;
    return true;
}

void Engine::releaseHeldInputs() {
    auto* layer = PlayLayer::get();
    if (layer) {
        bool const wasInjecting = m_injecting;
        m_injecting = true;
        for (std::size_t lane = 0; lane < m_heldButtons.size(); ++lane) {
            if (!m_heldButtons[lane])
                continue;
            int const button = static_cast<int>(lane % 3) + 1;
            bool const isPlayer1 = lane < 3;
            layer->handleButton(false, button, isPlayer1);
        }
        m_injecting = wasInjecting;
    }
    m_heldButtons.fill(false);
}

void Engine::stop() {
    releaseHeldInputs();
    m_state = State::Idle;
    m_nextEvent = 0;
    m_playbackWaiting = false;
}

void Engine::record(int frame, int button, bool player2, bool down) {
    if (m_state != State::Recording || frame < 0 || button < 1 || button > 3)
        return;
    m_macro.add(InputEvent{
        static_cast<std::uint32_t>(frame),
        static_cast<std::uint8_t>(button),
        player2 ? Player::P2 : Player::P1,
        down
    });
}

void Engine::playbackFrame(int frame, GJBaseGameLayer* layer) {
    if (m_state != State::Playing || !layer || frame < 0 || m_playbackWaiting)
        return;

    m_injecting = true;
    while (m_nextEvent < m_macro.events().size() &&
           m_macro.events()[m_nextEvent].frame <= static_cast<std::uint32_t>(frame)) {
        auto const& event = m_macro.events()[m_nextEvent++];
        std::size_t const lane =
            (event.player == Player::P2 ? 3u : 0u) + static_cast<std::size_t>(event.button - 1);
        m_heldButtons[lane] = event.down;

        // handleButton's third parameter is isPlayer1 in GD 2.2081.
        layer->handleButton(event.down, event.button, event.player == Player::P1);
    }
    m_injecting = false;

    // Do not turn Play mode off at the end. GucciBot's model keeps playback
    // armed and waits for the next attempt/reset to replay from frame zero.
    if (m_nextEvent >= m_macro.events().size())
        m_playbackWaiting = true;
}

void Engine::resetForAttempt() {
    if (m_state == State::Recording) {
        if (!m_macro.empty())
            (void)finishRecording();
        return;
    }

    if (m_state == State::Playing) {
        m_heldButtons.fill(false);
        m_nextEvent = 0;
        m_playbackWaiting = false;
    }
}

void Engine::finishAttempt() {
    if (m_state != State::Playing)
        return;
    releaseHeldInputs();
    m_nextEvent = m_macro.events().size();
    m_playbackWaiting = true;
}

void Engine::prepareForNextLevel() {
    if (m_state != State::Playing)
        return;
    m_heldButtons.fill(false);
    m_nextEvent = 0;
    m_playbackWaiting = false;
}

} // namespace luma
