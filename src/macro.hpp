#pragma once

#include <Geode/Geode.hpp>
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace luma {

enum class Player : std::uint8_t { P1 = 1, P2 = 2 };

struct InputEvent {
    std::uint32_t frame = 0;
    std::uint8_t button = 1;
    Player player = Player::P1;
    bool down = false;
};

enum class State { Idle, Recording, Playing };

class Macro final {
public:
    static constexpr std::uint32_t FormatVersion = 1;
    static constexpr std::uint32_t TickRate = 240;

    void clear();
    void add(InputEvent event);
    std::vector<InputEvent> const& events() const { return m_events; }
    bool empty() const { return m_events.empty(); }

    geode::Result<> save(std::filesystem::path const& path) const;
    static geode::Result<Macro> load(std::filesystem::path const& path);

private:
    std::vector<InputEvent> m_events;
};

class Engine final {
public:
    static Engine& get();

    State state() const { return m_state; }
    Macro& macro() { return m_macro; }
    Macro const& macro() const { return m_macro; }

    bool beginRecording();
    geode::Result<> finishRecording();
    bool beginPlayback();
    void stop();
    void record(int frame, int button, bool player2, bool down);
    void playbackFrame(int frame, GJBaseGameLayer* layer);

    // Called after GD resets an attempt. Playback stays enabled and starts
    // the loaded macro again, just like GucciBot's persistent Play mode.
    void resetForAttempt();
    void finishAttempt();
    void prepareForNextLevel();

    bool isInjecting() const { return m_injecting; }
    bool playbackWaiting() const { return m_playbackWaiting; }
    std::size_t playbackIndex() const { return m_nextEvent; }

private:
    void releaseHeldInputs();

    State m_state = State::Idle;
    Macro m_macro;
    std::size_t m_nextEvent = 0;
    std::array<bool, 6> m_heldButtons{};
    bool m_injecting = false;
    bool m_playbackWaiting = false;
};

std::filesystem::path macroPath();

} // namespace luma
